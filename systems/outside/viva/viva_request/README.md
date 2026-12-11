# outside.viva request

The request builder of the `viva` subsystem of Outside (T674b; `plan/wave5/port.md` 4.1 and the T674b row; rulings T1,
AR1, D49). It is the request half of the old builder of `systems/club/viva/vivawire` as one pure module with no state:
on each `outcall.go` of service 1 it emits the `outcall.request` of the call, or answers the go itself with one
`outcall.result` `REFUSED`. It never logs in by itself: `viva_sync` owns the token's life and sends the `TOKEN` go.

| Part | Content |
|---|---|
| module | `viva.request`; descriptor `viva_request_module`; C prefix `viva_request` |
| state | none (`state_bytes` 0, no selector); the work is in the scratch (`viva_request_scratch`, 4,096 bytes) |
| handler | `outcall.go` → `outcall.request`, or `outcall.result` (each at most one) |
| reads | `viva.config` (`viva_parse_config`, 72 bytes), so the request window and the parse window agree |
| service | 1 (`VIVA_REQUEST_SERVICE`, the one `viva_sync` sends) |

## The requests

| Operation | Request | Authorization | `to_blob` |
|---|---|---|---|
| `SALES` (1) | `GET www.vivapayments.com/api/transactions?dateFrom=<local>&dateTo=<local>` | merchant Basic | yes |
| `WALLETS` (2) | `GET www.vivapayments.com/api/wallets` | merchant Basic | yes |
| `BENEFICIARIES` (3) | `GET www.vivapayments.com/api/bankaccounts` | merchant Basic | yes |
| `ACCOUNT_TXNS` (4) | `POST api.vivapayments.com/dataservices/v2/accounttransactions/Search?PageSize=500&Page=<page>&OrderBy=Ascending`, `application/json`, `{"DateFrom":"<local+HH:MM>","DateTo":"<local+HH:MM>"[,"WalletId":<wallet>]}` | `Bearer <TAKEN access_token>` | yes |
| `TOKEN` (5) | `POST accounts.vivapayments.com/connect/token`, `application/x-www-form-urlencoded`, `grant_type=client_credentials`; capture `TAKEN access_token` and `PLAIN_NUMBER expires_in` (most 86,400) | account Basic | no |

Merchant Basic is `"Basic " BASE64(SECRET VIVA_MERCHANT_ID ":" SECRET VIVA_API_KEY)`, account Basic the same with
`VIVA_ACCOUNT_CLIENT_ID` and `VIVA_ACCOUNT_CLIENT_SECRET`; all are `lib/fmt/cred` templates, and the bearer names the
captured token by reference, so no secret and no token is in any event (`no_secret_in_any_event`,
`token_never_in_an_event`). The path and the body are one `LITERAL` each (ruling AR1). The expiry is plain number 0,
where `viva_parse` reads it. `<local>` is Sofia time (UTC+2 with the EU summer rule) as `YYYY-MM-DDTHH:MM:SS`; the
search adds the offset of that moment. The budget is capped at 15 s; `starts`, `start_by_us` and `deadline_us` are
copied from the go, and `go_seq` is the go's sequence.

Windows: the start is noon local of `viva.config`'s start day when it is set, else of the local day seven days before
`now_utc` (as `viva_parse`). A sales `from_utc` of 0 means the first window, start to start + 30 min; otherwise the
window must be forward and at most 72 h. A search (and a `TOKEN` go, which carries the search's argument) needs a page
above 0; `from_utc` 0 means the start, `to_utc` 0 means `now_utc`.

A go is answered with one `outcall.result` `REFUSED` (`exchanged` 0, `http` 0, `done_arg` zero, which `viva_sync`
reads as a build refusal) when its service is not 1, its operation is not 1 to 5, its `now_utc` or a window end is
outside `0 < utc < 7258032000` (1970–2199), the configured start day is outside the bank days, there is no start day
(no configuration and `now_utc` within the first week), a window is refused as above, the `viva.config` read is absent
or the scratch is short. Only when the engine refuses the reservation of an output does a go end with nothing emitted.
The head time decides nothing.

## Changes from the old builder

The token is not held here: the old builder kept it in its session and replaced it near its expiry; now `viva_sync`
decides when to send a `TOKEN` go and the driver keeps the token. Configuration text (`VIVA_SALES_FROM`,
`VIVA_TILL_TERMINALS`) is `viva_parse`'s instance configuration, and key checks are gone (the secrets are the host's; a
missing key is the driver's `NOT_CONFIGURED`, which `viva_sync` turns into its notes, a new token for the search, or
`ACCOUNT_OFF`). A bad start day still refuses every operation; dates are bounded to 1970–2199.

| Old case (`vivawire`) | Here |
|---|---|
| `sales_asks_the_window_in_{winter,summer}_local_time`, `wallets_and_beneficiaries_are_plain_gets`, `the_configured_start_is_the_noon_of_sales_from`, `without_sales_from_the_start_is_seven_days_back`, `the_search_*` | kept under their names |
| `a_search_without_a_token_asks_for_the_token`, `an_expired_token_or_one_inside_the_margin_is_replaced` | `a_token_go_asks_for_the_token`; when to ask is `viva_sync`'s |
| `the_till_terminals_are_copied_into_the_session` | none: the terminals are `viva_parse`'s configuration |
| `null_arguments_are_refused`, `a_request_that_does_not_fit_the_scratch_is_refused` | `a_missing_read_or_a_short_scratch_is_refused` |
| `another_adapter_an_unknown_op_or_no_clock_is_refused`, `sales_windows_must_be_forward_and_at_most_seventy_two_hours`, `a_search_page_zero_is_refused` | kept under their names |
| `a_missing_or_invalid_merchant_id_causes_no_call`, `a_missing_or_invalid_api_key_causes_no_call`, `absent_account_keys_switch_the_search_off` | none: the secrets are the host's (`NOT_CONFIGURED` from the driver) |
| `an_invalid_terminal_list_or_start_date_causes_no_call` | `an_invalid_start_day_is_refused_for_every_operation`; terminal lists are `viva_parse`'s |
| `no_key_and_no_secret_enters_the_session` | `no_secret_in_any_event`, `token_never_in_an_event` |
| `local_text_follows_sofia_time_in_winter_and_summer`, `offset_text_carries_the_offset_of_that_moment` | kept under their names |
| `basic_auth_is_standard_base64_with_padding` | the driver's template; `fx_merchant_basic` and `fx_account_basic` hold padded vectors every build test checks |
| `start_day_reads_the_key_or_goes_seven_days_back` | `start_utc_reads_the_config_or_goes_seven_days_back` |
| `the_hosts_are_the_three_vendor_production_hosts` | the build tests check every host |
| the money, time, status, cut, answer, token and layout cases | `viva_parse` and the catalog |

## The token across hosts

`lib/drv/secrets` stores a taken value only for the host that sent it (`https_capture.c`; test
`a_taken_value_is_filled_only_for_the_host_it_came_from`) unless the credentials file has a passage for it (T547c): the
token comes from `accounts.vivapayments.com` and the search goes to `api.vivapayments.com`, so the file needs
`VIVA_TAKEN_HOSTS=accounts.vivapayments.com,api.vivapayments.com`. Without it, or after a restart (the token is kept
in memory only), the bearer fill finds no secret and the search is refused before any exchange; `viva_sync` then
takes a token again, and turns the search off only when the new token still cannot reach it (T677e).

## Files

`viva_request.h` (constants, texts, start), `src/viva_request_plan.c` (checks of a go, start day, windows), `_text.c`
(local and offset texts), `_form.c` (paths and bodies), `_wire.c` (methods, hosts, templates, the fixed part), `_on.c`
(the handler), `_glue.c` (the descriptor). Tests: `build`, `refuse`, `secret`, `stored`, `module`, `text`; the bench
opens `viva_parse` beside the module so the `viva.config` read is the real selector, and `tests/viva_request_direct.c`
calls the handler with a fake output for the read and scratch cases.

The fuzz `viva_request_fuzz` compares every output with a plain-C model of its own (`tests/viva_request_model*.c`):
on a direct path (any configuration, absent read, short scratch, any head time) for most inputs, and through the kit
for one in sixteen after folding up to 3 stored gos with extreme fields. Repeatable run of the built binary:

```
setarch -R <binary> -seed=1 -runs=200000 -reload=0
```
