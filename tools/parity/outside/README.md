# tools/parity/outside

Scripted outside services for the parity runners (`plan/wave5/port.md` T677a–d). Both runners (`tools/parity/old`
and `tools/parity/new`) take a `parity_outside_setup` (which services, 1 iCash, 2 D1, 4 Viva, and the venue's
configuration text) and answer every request to those services from the case's `answer` steps.

## What it does

- **Credentials.** `parity_outside_credentials` writes invented values for every secret of the chosen services, in
  the old form (`KEY=value`) or the new one (also `<KEY>_HOSTS=<host>`, the host each key goes to: Viva's merchant key
  to `www`, its account client to `accounts`; and with Viva the passage `VIVA_TAKEN_HOSTS=accounts.vivapayments.com,api.vivapayments.com`,
  so the token taken from `accounts` is the bearer at `api`, T677c), then the venue text. The values are canaries:
  none of them may reach the raw file or the lake.
- **Routes.** `parity_outside_route_of` names a request by service and operation, the words of an `answer` step:
  iCash by its method after `/clientapi/v1/` (`operations-list.<status>` by the `OperationStatus` field, lower case;
  `add-sale-item-group.update` when the form edits a group); Viva by its path without the query, `/` written `.`,
  lower case (`api.wallets`); D1 (a POST to a path ending `/query`) as `query.<verb>`, the first word of the body's `sql`
  in lower case (`query.insert`, `query.update`), so a case tells writes from reads; a read (`select` or `with`) of a
  known stream is `query.select.<stream>` by a mark of its statement (`changed`, `events`, `series`, `missing`, `check`,
  `all`), so a case answers each stream whatever order the calls take; `query` alone when the body has no `sql` string
  (`src/outside_d1.c`, T677b). The account and database in the path never name a route.
- **Queue.** An `answer` step for a scripted service is queued; a request takes the first queued answer of its service
  and operation, in step order. A request with none is answered `UNREACHABLE`, not exchanged, and counted.
- **Exchange log.** Each request routed is one line, `<step> <service> <operation> <status> <method> <path> <body>`,
  status 0 when unanswered, the three texts escaped as in a transcript. `parity_outside_mask` writes `*` for the
  values of `nonce` and `signature`, which follow the clock.
- **Canaries.** `parity_outside_canary_in` looks for each secret of 8 bytes or more of the given services, as bytes
  (the raw file) or as lower-case hex (the rows `lakeprint` writes for the lake).

## Tests

`outside_route_test` (routes of each service, services not asked for, lengths), `outside_queue_test` (queue order
and room, the two credential forms, the service digit, the log line, the mask, canaries in both spellings),
`outside_route_fuzz` (routes, the mask and the canary scan over any request).
