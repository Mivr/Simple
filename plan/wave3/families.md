# Wave 3 contract: tool families (one MCP tool per family, with an `action`)

*2026-11-30 · T303-families · binds the implementers of T303-mcp, T303-club and T303-conformance, and T302-registry
for the three wave 3 families*

[plan/wave3.md](../wave3.md) and [plan/wave2.md](../wave2.md) (sections 2, 4, 7, 8, 9 and the rulings of section 11)
bind this file. The contracts of the wave 3 tool modules are [notify.md](notify.md) section 6, [bank.md](bank.md)
section 9 and [invoices.md](invoices.md) section 5.

## 1. Purpose and scope

The MCP server lists one tool per family instead of one tool per operation: 12 tools instead of 71. A family tool
takes `action` (which operation) plus that operation's arguments, and runs the existing tool function unchanged.

Owner decision: a family carries the union of its actions' flags (any write: not read-only; any destructive:
destructive), although reads then look like writes to clients.

Kept exactly as today: every tool function (`mcp_tool_fn`), its argument parsing, its output text, its table row
(name, title, description, schema, flags), the order of `app_toolsets` and of each tool table, `CLUB_CALLED`
(`toolset` and `tool` are still the indices of the tool that ran, so the log format, replay and the log tests do not
change), `admit` and its signature.

Out of scope: rewording any tool's description or output text; argument aliases; old tool names as callable tools;
families that span toolsets in the club (the generic layer allows it, the club does not use it); prompts, resources,
`outputSchema`.

## 2. Decisions

1. **Generic support lives in `lib/fmt/mcp`**, with no system string. The system declares its families as data
   (`mcp_family_t`); `mcp` lists them, composes each family's description, schema and annotations from the member
   tools' own rows at `tools/list` time, and dispatches `tools/call`. Nothing is written twice, so a family cannot
   drift from its tools.
2. **The club's families are declared in `systems/club/root/app/src/registry.c`**, beside `app_toolsets`, because
   the test registries (`tests/appreg.c`, `netreg.c`, `netreg5.c`, `noaccessreg.c`, `clubd/tests/loopreg.c`)
   replace `registry.o` as a whole: each test registry declares no families, so its tests keep calling their invented
   tools by name (plain mode). The tool modules do not change.
3. **Dispatch happens inside `mcp`**, before `admit`, so `admit` receives the member tool's real `(toolset, tool)`
   indices and `CLUB_CALLED` stays as it is.
4. **`action` is removed from the arguments** before the member tool runs. Every existing parser refuses unknown
   arguments (`caltool_args.c:83`, `peopletool_tools.c:8-12`, `synctool`'s `Bad argument <key>: get_sync_status
   takes no arguments.`, `reqtool_args.c:39`, `moneytool_args.c:34`, `postool_args.c:65`, `resvtool_args.c:47`,
   `shifttool_args.c:45`, `ledgertool_args.c:24`; the wave 3 contracts do the same: `unknown argument: <name>.` /
   `Bad argument <name>`). So no parser changes; `mcp` hands each tool exactly the arguments it would have received
   as a plain tool.
5. **Old tool names are not callable.** A `tools/call` with an old name in family mode answers a tool error that
   names the family and action to use (section 3.5); nothing runs.
6. **Old names stay visible in parentheses** in each family description (`- counts (list_cash_counts): ...`),
   because the unchanged descriptions and about 30 unchanged output strings name other tools by their old names
   (for example `use edit_request`, `from list_categories`, `call get_sync_status afterwards`).
7. **Description budget: at most 2,048 bytes per family description.** Claude Code cuts a tool description (and the
   server instructions) longer than 2,048 characters with an invisible `… [truncated]`. The per-action lines are
   therefore one short sentence plus the argument names; the details stay in each property's description.

## 3. `lib/fmt/mcp` (task T303-mcp)

### 3.1 Header change (`lib/fmt/mcp/mcp.h`)

Added after `mcp_toolset_t`:

```c
typedef struct {
    core_str_t name;
    core_str_t summary;
    core_str_t tool;
} mcp_action_t;

typedef struct {
    core_str_t name, title, summary;
    const mcp_action_t *actions;
    size_t n_actions;
} mcp_family_t;
```

`mcp_server_t` gains two members at its end, after `admit_ctx`:

```c
    const mcp_family_t *families;
    size_t n_families;
```

- `mcp_action_t.name`: the value of `action`; `summary`: one sentence, what it does; `tool`: the name of the tool
  (in any toolset of the server) it runs.
- `mcp_family_t.name`: the tool name clients see; `title`: its title; `summary`: the first line of its description.
- `n_families` 0 is **plain mode**: everything behaves exactly as today, byte for byte. `n_families` > 0 is **family
  mode**: sections 3.3 to 3.5.

This header change is not made in this task: appending members breaks every positional initializer under `-Wextra
-Werror` (missing field initializers). T303-mcp appends `, NULL, 0` to all seven: `lib/fmt/mcp/tests/setfx.c:56`,
`lib/fmt/mcp/tests/fixture.c:130`, `lib/fmt/mcp/tests/handle_fuzz.c:93`, `systems/club/root/app/src/open.c:59`,
`systems/club/root/route/tests/route_test.c:46`, `systems/club/people/peopletool/tests/peopletool_table_test.c:105`
(and any initializer a wave 3 task adds before T303-mcp lands; the wave 3 table tests should use designated
initializers).

### 3.2 Validity (`src/valid.c`, checked on every call like today)

In family mode, in addition to today's rules, the server is invalid (`mcp_handle` returns false, `{500, false}`) when:

- `families` is NULL; a family's `actions` is NULL or `n_actions` is 0;
- a string of a family or action has a NULL pointer with a non-zero length; a family `name`, an action `name` or an
  action `tool` is empty;
- two families have the same name; two actions of one family have the same name;
- an action's `tool` names no tool of the server;
- a tool of the server is the `tool` of no action, or of more than one action (across all families).

So every tool is reachable through exactly one (family, action), and a toolset appended without its family stops the
server at start (`app_self_test`, below). A family name may equal a tool name; family names are looked up first.

### 3.3 `tools/list` in family mode

`tools` lists the families in table order, one entry each, and no plain tool:

| Member | Value |
|---|---|
| `name` | the family name |
| `title` | the family title (left out when empty) |
| `description` | section 3.3.1 |
| `inputSchema` | section 3.3.2 |
| `annotations` | today's table of `methods.c`, applied to the union flags of section 3.3.3 |

A member schema that is not a valid schema (today's rule), or two uses of one property that are incompatible
(3.3.2), make the whole `tools/list` a 500 `-32603`, as a bad schema does today. Everything is composed in `scratch`
and rewound after the call; a `scratch` too small is a 500 like today.

#### 3.3.1 Description

Lines joined by one `\n`, no trailing newline:

```
<family summary>
Give action and that action's arguments; others are refused. Answers may name an action by its old tool name, shown in parentheses.
- <action name> (<tool name>): <action summary> Arguments: <p1>, <p2> (required), <p3>.
- <action name> (<tool name>): <action summary> No arguments.
```

One `- ` line per action in table order. The arguments are the member schema's `properties` keys in source order,
joined by `, `; a key listed in the member's top-level `required` array is followed by ` (required)`. A member with
no properties gets `No arguments.` instead of `Arguments: ...`.

Example (the `money` family; the arguments come from today's tables):

```
Income per night from the point of sale, and income forecasts. Amounts in euro, VAT included. A forecast set here is immediate.
Give action and that action's arguments; others are refused. Answers may name an action by its old tool name, shown in parentheses.
- get (get_night_income): Income of one night, split bar, door and other, with its forecast. Arguments: date, event_id.
- list (list_income): Income night by night over at most 62 nights, with totals. Arguments: from_date (required), to_date (required), offset.
- set_forecast (set_night_forecast): Set the forecast of one night by hand. Arguments: date (required), expected (required), low, high, bar, door.
```

#### 3.3.2 Input schema

```
{"type":"object","properties":{"action":{"type":"string","enum":[<action names in table order>],"description":"What to do: one of the actions in the tool description."},<merged properties>},"required":["action"],"additionalProperties":false}
```

Merged properties: every property name of the member schemas, in order of first appearance (actions in table order,
each member's properties in source order). A property used by one action is its sub-schema as written, with its
`description` replaced as below. A property used by several actions (its *uses*) is merged:

- **Compatible** when the uses' sub-schemas, with the members `description`, `enum`, `minimum`, `maximum` and
  `default` removed, serialise to the same bytes (compact, source order). Otherwise the family is invalid for
  `tools/list` (500).
- The merged sub-schema is the first use's, members in its source order, with:
  - `enum`: when every use has one, the union of the values in order of first appearance (values compared as compact
    JSON text); otherwise removed;
  - `minimum` / `maximum`: when every use has it and all are integers (`json_get_i64`), the least minimum / the
    greatest maximum; when every use has it with the same text, that text; otherwise removed;
  - `default`: kept when every use has it with the same text; otherwise removed;
  - `description`: the composed text below, in the first use's `description` position, or last when the first use
    has none.
- No per-property `required`: the top-level `required` is `["action"]` only. Each member tool still refuses its own
  missing arguments with its own text.

Composed property description: group the uses by identical description text, groups in order of first use. A group
is `<action>, <action>: <description>`, or `<action>, <action>.` when the description is empty or absent. Groups are
joined by one space when the previous group ends with `.`, else by `; `.

Examples (from today's tables):

```json
"offset":{"type":"integer","minimum":0,"maximum":6656,"description":"list: Matching lines to skip; the last line of a cut answer gives it. summary: Nights of the till list to skip; the last line of a cut answer gives it. counts: Counts to skip; the last line of a cut answer gives it."}
"party_size":{"type":"integer","minimum":2,"maximum":6,"description":"update: The new number of guests. book."}
```

#### 3.3.3 Union flags

| Members | Family flags |
|---|---|
| all `MCP_TOOL_READ_ONLY` | `MCP_TOOL_READ_ONLY` |
| otherwise | `MCP_TOOL_DESTRUCTIVE` when any member has it, plus `MCP_TOOL_IDEMPOTENT` when every member is read-only or has `MCP_TOOL_IDEMPOTENT` |

The result is always one of the five valid values.

### 3.4 `tools/call` in family mode

In this order (the checks before the lookup are today's):

1. `params.name` must be a string (today's `-32602`). Modern admission compares `Mcp-Name` with it (today's rule).
2. Look the name up among the families. Not a family:
   - it is the name of a member tool: section 3.5;
   - otherwise today's `-32602` "Unknown tool".
3. `arguments` present and not an object: today's `-32602`; nothing runs.
4. Resolve the action from `arguments.action`. Failure is a tool error: HTTP 200, `{"content":[{"type":"text",
   "text":<text>}],"isError":true}` (+ `resultType` modern); `admit` is not called and nothing runs.

   | Case | Text |
   |---|---|
   | `arguments` absent, or no member `action` | `action: required; give one of <a1>, <a2>, ..., <an>.` |
   | `action` not a string, or not an action name of the family (byte comparison) | `action: give one of <a1>, <a2>, ..., <an>.` |

   The names are the family's action names in table order, joined by `, `. Example (`cash`): `action: give one of
   list, balance, summary, counts, add, void, count, book_till.`
5. Build the member's arguments: an object holding every member of `arguments` except the top-level `action`, in
   source order, values unchanged (an object with only `action` becomes `{}`; never NULL). Build it in `scratch`:
   write the object with the DOM emitter of `src/emit.c` into a buffer of `3 x in->body.len + 2` bytes (the writer
   turns a 2-byte escape such as `\n` into at most 6 bytes, so this always fits) and parse it with `json_parse` and
   the default limits. A `scratch` too small for either is a 500 `-32603`; nothing runs, `admit` is not called.
6. `admit(admit_ctx, toolset, tool, text_scratch)` with the indices of the member tool (today's rules and texts).
7. Run the member tool with its own toolset's `ctx`, the built arguments and `text_scratch` (today's rules: false,
   overflow or bad UTF-8 is a 500).

The member's text and `is_error` are returned unchanged. The arguments a member receives are exactly those a client
would have sent to the plain tool, so every argument error text is today's.

### 3.5 An old tool name in family mode

`tools/call` naming a member tool (not a family): a tool error (HTTP 200, `isError` true), nothing runs, `admit` is
not called:

```
Unknown tool <tool>: it is now the tool <family> with action <action>.
```

Example: `Unknown tool list_cash_counts: it is now the tool cash with action counts.` Clients that cached the old
list (a ChatGPT workspace keeps a frozen snapshot until an admin selects Refresh) get this text and can recover by
reading `tools/list` again; Claude reads `tools/list` per conversation.

### 3.6 Cost

A call looks up the family (linear), its action (linear) and the member tool by name (linear in the tools, at most
96). Validity adds a quadratic check over actions and tools (71 x 71 comparisons with wave 3). `tools/list` parses
each member schema once per family and compares property uses pairwise inside a family (at most 10 actions).

### 3.7 README

`lib/fmt/mcp/README.md` gains a section "Families" with sections 3.1 to 3.6 and the new tests in "Layout".

## 4. The club (task T303-club)

### 4.1 Registry

`systems/club/root/app/src/registry.h` adds:

```c
extern const mcp_family_t *const app_families;
extern const size_t app_n_families;
```

`registry.c` holds the families of section 5 as `static const mcp_action_t` arrays and one `static const
mcp_family_t` array, in the family order of section 5.1, actions in the order of section 5.2, and defines
`app_families` (that array) and `app_n_families` (its length). Strings are `{"text", sizeof "text" - 1}` like the
tool tables. Each test registry defines `const mcp_family_t *const app_families = NULL;` and `const size_t
app_n_families = 0;` (`tests/appreg.c`, `tests/netreg.c`, `tests/netreg5.c`, `tests/noaccessreg.c`,
`systems/club/root/clubd/tests/loopreg.c`).

The family order is fixed for `tools/list` only; it is not in the log. Actions refer to tools by name, so the
append-only rule of `app_toolsets` and of each tool table (ruling 18) is untouched.

### 4.2 Limits

- `APP_TOOLS_MAX` stays the cap on tools in all toolsets, which is now the internal action table: 54 today, 71 with
  wave 3, raised to 96 by T302-registry as reviewed. No new storage depends on it.
- Families need no storage (const data). `counts_fit` in `src/bind.c` also requires `app_n_families <=
  APP_TOOLSETS_MAX` (16); otherwise `APP_E_TOOLS`.
- `src/open.c` builds `server_` with `app_families, app_n_families` after `a`. `app_self_test` (already run at open)
  runs `tools/list`, so a missing family, a duplicate or an incompatible property stops `clubd` at start with
  `APP_E_TOOLS`.

### 4.3 Server instructions (`src/open.c`, `k_instructions`), exact

```
Runs one venue: its events, people, staff, money, point of sale and more, some of it mirrored from outside systems. Each tool covers one area: call it with action, which names what to do, and that action's arguments; the tool's description lists its actions. Each area says whether its changes are immediate or wait for an outside system. Times are the venue's local time unless a tool says otherwise.
```

(401 bytes: within ChatGPT's "first 512 characters" and Claude Code's 2,048. It names no wave 3 area, so T302 does
not change it.)

### 4.4 Tests of the app (`systems/club/root/app/tests/`)

- `appfx.h`/`appfx.c` gain `core_str_t fx_act(app_t *a, const char *headers, const char *family, const char *action,
  const char *arguments, app_serve_t *kind)` and `fx_act_as(a, email, family, action, arguments)`: `arguments` is the
  JSON text of the other members without braces (`""` for none); the request is `{"name":<family>,"arguments":
  {"action":<action>[,<arguments>]}}`.
- Every `tools/call` of a real tool in a test that links the real registry (`_FIXTURES` tests: `app_import_test`,
  `app_serve_test`, `app_caller_test`, `app_write_test`, `app_wave1_log_test`, `app_credentials_test`,
  `app_import_poll_test`) changes to `fx_act` with the mapping of section 5.2: today `list_people` (16 calls),
  `add_person` (7), `get_sync_status` (5), `update_person` (4), `sync_now`, `list_upcoming_events`,
  `get_reservation` (2 each), `update_reservation`, `remove_person`, `list_series`, `list_reservations` (1 each).
  The expected texts do not change. Calls of invented tools (`show_records`, `put_two`, ...) stay: their registries
  have no families.
- `app_write_test`: `REGISTERED_TOOLS` 54 becomes `REGISTERED_FAMILIES` 9 (12 after T302); the list test checks
  the family names in the order of section 5.1; `CLUB_CALLED.toolset` / `.tool` assertions keep today's values
  (they are the member's indices).
- New `app_families_test.c` (with `_FIXTURES`, real registry): (1) `tools/list` lists exactly the families of section
  5.1 in order with their titles and annotations of section 5.1; (2) each family's `action` enum is the action list
  of section 5.2; (3) each description is at most 2,048 bytes and its `- ` lines name the old tools of section 5.2 in
  order; (4) the whole `tools/list` body is under 64 KiB; (5) for one read action and one write action of every
  family that exists today, the family call answers the same text and `is_error` as the member tool function
  called directly (`app_toolsets[i]->tools[k].call`, bound context, the same arguments without `action`) on a
  second app opened over the same log; (6) a write through a family writes `CLUB_CALLED` with the member's indices
  (for example `people`/`add` gives toolset 1, tool 1); (7) missing and unknown `action` texts; (8) an old name gives
  the section 3.5 text and writes nothing.
- `systems/club/root/clubd/tests`: `loop_test.c` and `loop_net_test.c` use `loopreg.c` (no families): unchanged.

### 4.5 README

`systems/club/root/app/README.md`: the families (section 5), that `CLUB_CALLED` holds the member's indices, the new
instructions, the new limit check.

## 5. The families

### 5.1 Family table

`#` is the family order and also the toolset's index in `app_toolsets` (9 to 11 after T302-registry appends
`alerttool`, `banktool`, `invtool` in that order). Flags: D destructive, I idempotent.

| # | Family tool | Toolset (`club_toolset_t`) | Title | Flags of the family |
|---|---|---|---|---|
| 0 | `calendar` | `caltool_toolset` (`caltool`) | Calendar | read-only |
| 1 | `people` | `peopletool_toolset` (`people`) | People | D |
| 2 | `sync` | `synctool_toolset` (`synctool`) | Sync | I |
| 3 | `feedback` | `reqtool_toolset` (`reqtool`) | Feedback | D |
| 4 | `money` | `moneytool_toolset` (`money`) | Money | I |
| 5 | `pos` | `postool_toolset` (`postool`) | Point of sale | D |
| 6 | `reservations` | `resvtool_toolset` (`reservations`) | Table reservations | D |
| 7 | `shifts` | `shifttool_toolset` (`shifttool`) | Staff shifts | D |
| 8 | `cash` | `ledgertool_toolset` (`cash`) | Cash ledger | D |
| 9 | `notifications` | `alerttool_toolset` (`notifications`) | Notifications | D+I |
| 10 | `bank` | `banktool_toolset` (`bank`) | Bank | D |
| 11 | `invoices` | `invtool_toolset` (`invoices`) | Supplier invoices | D |

The flags follow section 3.3.3. Today only `calendar` stays read-only; `sync` and `money` become idempotent writes;
the others destructive writes. Consequences the owner accepted: ChatGPT asks for confirmation on every call of a
write family (reads included), and accounts limited to read actions can use only `calendar`.

### 5.2 Actions (complete mapping, old tool name to family and action)

Action names are short verbs, made `verb_noun` where one family holds two kinds of record (`pos`: products and
categories; `shifts`: shifts, defaults and positions; `bank`: payments and requests; `invoices`: files and
invoices). "Old tool (index)" is the tool's index in its table, the value written into `CLUB_CALLED.tool`. The action
summary text is exact.

#### `calendar`

Summary: `The venue's calendar: published events, events by night and event series. Reads only.`

| Action | Old tool (index) | Tool flags | Action summary |
|---|---|---|---|
| `upcoming` | `list_upcoming_events` (0) | read-only | `Upcoming published events, soonest first, with times in UTC.` |
| `find` | `find_events` (1) | read-only | `Events of one night or a range of nights, past or future, with the event ids other tools take.` |
| `series` | `list_series` (2) | read-only | `Event series with their ids and number of upcoming events.` |

#### `people`

Summary: `The venue's people (staff and owners) and their sign-in emails. Changes are immediate.`

| Action | Old tool (index) | Tool flags | Action summary |
|---|---|---|---|
| `list` | `list_people` (0) | read-only | `People in id order; removed ones only with include_removed.` |
| `add` | `add_person` (1) | 0 | `Add a person; returns the new id.` |
| `update` | `update_person` (2) | I | `Rename a person or set or clear the sign-in email.` |
| `remove` | `remove_person` (3) | D+I | `Remove a person from the active list; cannot be undone.` |

#### `sync`

Summary: `The outside systems this server mirrors (point of sale, website and others): their sync state, and a sync on request that runs in the background without waiting.`

| Action | Old tool (index) | Tool flags | Action summary |
|---|---|---|---|
| `status` | `get_sync_status` (0) | read-only | `When each outside system last synced or failed, and what still waits to be sent.` |
| `run` | `sync_now` (1) | I | `Sync one or all outside systems in the background now; then check status.` |

#### `feedback`

Summary: `Feature requests and bug reports about this server, with comments and statuses. Changes are immediate.`

| Action | Old tool (index) | Tool flags | Action summary |
|---|---|---|---|
| `request` | `request_feature` (0) | 0 | `Ask for a new function of this server.` |
| `report` | `report_bug` (1) | 0 | `Report that something on this server does not work.` |
| `list` | `list_requests` (2) | read-only | `Requests and reports, most recently changed first, 20 per call.` |
| `get` | `get_request` (3) | read-only | `One request in full, with history and comments.` |
| `comment` | `comment_on_request` (4) | 0 | `Add a comment to a request.` |
| `edit` | `edit_request` (5) | 0 | `Change the title or body of your own open request.` |
| `withdraw` | `withdraw_request` (6) | D | `Withdraw your own open request.` |
| `set_status` | `set_request_status` (7) | 0 | `Move a request to another status.` |

#### `money`

Summary: `Income per night from the point of sale, and income forecasts. Amounts in euro, VAT included. A forecast set here is immediate.`

| Action | Old tool (index) | Tool flags | Action summary |
|---|---|---|---|
| `get` | `get_night_income` (0) | read-only | `Income of one night, split bar, door and other, with its forecast.` |
| `list` | `list_income` (1) | read-only | `Income night by night over at most 62 nights, with totals.` |
| `set_forecast` | `set_night_forecast` (2) | I | `Set the forecast of one night by hand.` |

#### `pos`

Summary: `The bar and door menu on the point-of-sale system (POS): products and categories. Changes wait until the POS accepts them.`

| Action | Old tool (index) | Tool flags | Action summary |
|---|---|---|---|
| `list_products` | `list_products` (0) | read-only | `Products with price, category and sync state.` |
| `list_categories` | `list_categories` (1) | read-only | `Menu categories with their counts and defaults.` |
| `add_product` | `add_product` (2) | 0 | `Ask the POS to add a product.` |
| `update_product` | `update_product` (3) | I | `Ask the POS to change a product's name, category or price.` |
| `remove_product` | `remove_product` (4) | D+I | `Take a product off sale (it stays as retired).` |
| `restore_product` | `restore_product` (5) | I | `Put a retired product back on sale.` |
| `check_changes` | `get_product_change` (6) | read-only | `Whether changes asked for here reached the POS.` |
| `add_category` | `add_category` (7) | 0 | `Ask the POS to add a category.` |
| `update_category` | `update_category` (8) | I | `Ask the POS to rename a category or change its order.` |
| `remove_category` | `remove_category` (9) | D+I | `Say how to delete a category, or drop one not yet on the POS.` |

#### `reservations`

Summary: `Table reservations of club events, mirrored with the website. Changes wait until the website has them.`

| Action | Old tool (index) | Tool flags | Action summary |
|---|---|---|---|
| `list` | `list_reservations` (0) | read-only | `Reservations of one event or one night.` |
| `get` | `get_reservation` (1) | read-only | `One reservation in full, with its history.` |
| `update` | `update_reservation` (2) | 0 | `Change table, party size, arrival or notes.` |
| `cancel` | `cancel_reservation` (3) | D | `Cancel a reservation, with a reason.` |
| `reinstate` | `reinstate_reservation` (4) | 0 | `Make a cancelled reservation active again.` |
| `book` | `book_reservation` (5) | 0 | `Book a table for a guest.` |

#### `shifts`

Summary: `Staff shifts of club events, series default shifts and staff positions. Changes are immediate.`

| Action | Old tool (index) | Tool flags | Action summary |
|---|---|---|---|
| `list` | `list_shifts` (0) | read-only | `Shifts by event, night, range of nights or person.` |
| `mine` | `my_shifts` (1) | read-only | `Your own upcoming shifts.` |
| `assign` | `assign_shift` (2) | I | `Put a person on a shift.` |
| `unassign` | `unassign_shift` (3) | D+I | `Take a person off a shift; the shift stays open.` |
| `add` | `add_shift` (4) | 0 | `Add one shift to one event.` |
| `remove` | `remove_shift` (5) | D | `Remove one open shift from one event.` |
| `list_defaults` | `list_default_shifts` (6) | read-only | `Default shifts of event series.` |
| `set_defaults` | `set_default_shifts` (7) | D+I | `Replace the default shifts of a series.` |
| `list_positions` | `list_positions` (8) | read-only | `Staff positions with default pay.` |
| `set_position` | `set_position` (9) | I | `Add a position or change its name or pay.` |

#### `cash`

Summary: `The club's cash ledger: cash put in and taken out, cash counts and the till cash of each night. Amounts in euro. Changes are immediate.`

| Action | Old tool (index) | Tool flags | Action summary |
|---|---|---|---|
| `list` | `list_cash_ledger` (0) | read-only | `Ledger lines of a range of nights with the balance after each.` |
| `balance` | `get_cash_balance` (1) | read-only | `Book balance now or after a night, with the last count.` |
| `summary` | `get_cash_summary` (2) | read-only | `Sums over a range of nights, and POS cash against till cash per night.` |
| `counts` | `list_cash_counts` (3) | read-only | `Cash counts of a range of nights with their differences.` |
| `add` | `add_cash_entry` (4) | 0 | `Record cash put in or taken out.` |
| `void` | `void_cash_entry` (5) | D | `Void an entry; it stays listed as voided.` |
| `count` | `record_cash_count` (6) | 0 | `Record a count of the cash against the book.` |
| `book_till` | `book_till_cash` (7) | 0 | `Book one night's POS cash as one income entry.` |

#### `notifications` (wave 3, added by T302-registry)

Summary: `Notifications the system raised for the team: unpaid invoices, overdue payment requests, card income gaps, failing outside systems. Changes are immediate.`

| Action | Old tool (index) | Tool flags | Action summary |
|---|---|---|---|
| `list` | `list_notifications` (0) | read-only | `Notifications, newest first; open ones by default.` |
| `mark_done` | `mark_notification_done` (1) | D+I | `Mark a notification done, with an optional note; final.` |

#### `bank` (wave 3, added by T302-registry)

Summary: `Card income from Viva against the fiscal receipts, the Viva wallet, and payment requests a person pays in the Viva app. Changes are immediate and stay in this system; it never moves money.`

| Action | Old tool (index) | Tool flags | Action summary |
|---|---|---|---|
| `card_income` | `get_card_income` (0) | read-only | `Viva card income against the receipts, per night or one night in detail.` |
| `wallet` | `get_wallet` (1) | read-only | `Wallet balances and saved beneficiaries as last read from Viva.` |
| `request_payment` | `request_payment` (2) | 0 | `Record a payment request to pay in the Viva app.` |
| `list_requests` | `list_payment_requests` (3) | read-only | `Payment requests, or one in detail.` |
| `mark_paid` | `mark_payment_paid` (4) | 0 | `Record that a request was paid in the Viva app.` |
| `cancel_request` | `cancel_payment_request` (5) | D | `Cancel an open payment request.` |

#### `invoices` (wave 3, added by T302-registry)

Summary: `Supplier invoice files found in the invoices folder, what was read from them, and how each was paid. Changes are immediate and stay in this system.`

| Action | Old tool (index) | Tool flags | Action summary |
|---|---|---|---|
| `submit_file` | `submit_invoice_file` (0) | I | `Record a file found in the folder (for the reader).` |
| `list_files` | `list_invoice_files_to_read` (1) | read-only | `Files waiting to be read (for the reader).` |
| `submit_reading` | `submit_invoice_reading` (2) | I | `Record what was read from a file (for the reader).` |
| `list` | `list_invoices` (3) | read-only | `Invoices with what is needed to pay them, and totals.` |
| `get` | `get_invoice` (4) | read-only | `One invoice with everything known about it.` |
| `correct` | `correct_invoice` (5) | 0 | `Correct fields as a person read them.` |
| `link_payment` | `link_invoice_payment` (6) | 0 | `Link an invoice to a cash entry or mark it paid elsewhere.` |
| `unlink_payment` | `unlink_invoice_payment` (7) | D | `Remove an invoice's payment link.` |
| `mark_not_invoice` | `mark_not_an_invoice` (8) | D | `Mark a file as not an invoice.` |

71 actions: 54 today, 17 in wave 3. No action name is used twice in a family; every action is a plain lower-case
word or `verb_noun`.

## 6. Property clashes

Checked by merging every family with the rules of 3.3.2 from the live tables (54 tools, dumped from the release
build) and from the wave 3 contracts (17 tools; where a contract gives only argument names, a probable schema).

**No incompatible clash**: in every family, a property name shared by several actions has the same type, items and
nested schema everywhere. So no property needs renaming and no tool changes.

**Merged keywords** (handled by 3.3.2):

| Family | Property | Uses | Merged |
|---|---|---|---|
| `feedback` | `status` | `list`: filter enum of 12 (with `open`, `withdrawn`); `set_status`: new status, enum of 10 | union of 12; `set_request_status` keeps refusing `open` and `withdrawn` with its own text |
| `pos` | `offset` | `list_products` max 512; `check_changes` max 256 | max 512; each parser keeps its own range |
| `cash` | `offset` | `list` max 6656; `summary` max 366; `counts` max 512 | max 6656 |

**Same schema, different meaning** (the composed description names each action's meaning):

| Family | Property | Meanings |
|---|---|---|
| `people` | `name`, `email` | the new person's value (`add`) / the new value (`update`; `email` `""` clears) |
| `feedback` | `status`, `title`, `body`, `note` | filter / new status; new text in `edit` |
| `pos` | `category` | filter (`list_products`), the product's category (`add_product`, `update_product`), the category acted on (`update_category`, `remove_category`) |
| `pos` | `name` | product label / category name (both 1 to 56 bytes) |
| `pos` | `product_id` | the product acted on / filter (`check_changes`, optional) |
| `reservations` | `date`, `table`, `arrival`, `notes` | filter or event choice / value; `update` values are new values |
| `shifts` | `offset`, `pay_cents`, `person` | what is skipped differs per list; shift pay / position default pay; filter / the person put on a shift |
| `cash` | `kind`, `category`, `direction` | filter (`list`) / the entry's value (`add`) |
| `cash` | `date`, `from_date`, `to_date`, `note` | defaults differ per action; `note` is the entry's purpose (`add`) / a remark (`count`) |
| `bank` | `from_date`, `to_date` | bar nights (`card_income`) / local days of wallet transactions (`wallet`) |
| `bank` | `offset`, `request_id` | skipped Viva payments / skipped requests; filter (`list_requests`) / required target (`mark_paid`, `cancel_request`) |
| `invoices` | `reason` | the reader's remark or reason (`submit_reading`) / a person's reason (`mark_not_invoice`) |
| `invoices` | `md5`, `offset`, `invoice_id` | the new file's checksum / a lookup key; files / invoices skipped |

`notifications` and `calendar` have no shared property with two meanings. `money`'s `date` is the same night in
`get` and `set_forecast`.

When T302-registry adds the real wave 3 tables, `app_self_test` re-checks compatibility at start, and
`app_families_test` fails on a clash: a wave 3 schema that turns out incompatible is fixed in that tool's table
before the family ships.

## 7. Text budget

Measured from the live tables plus the wave 3 contracts (description bytes, merged schema bytes):

| Family | Actions | Description | Schema |
|---|---|---|---|
| `calendar` | 3 | 615 | 1,083 |
| `people` | 4 | 649 | 691 |
| `sync` | 2 | 527 | 333 |
| `feedback` | 8 | 1,129 | 2,631 |
| `money` | 3 | 668 | 1,332 |
| `pos` | 10 | 1,507 | 3,165 |
| `reservations` | 6 | 1,048 | 1,834 |
| `shifts` | 10 | 1,416 | 2,789 |
| `cash` | 8 | 1,369 | 4,065 |
| `notifications` | 2 | 551 | 814 |
| `bank` | 6 | 1,149 | 2,142 |
| `invoices` | 9 | 1,929 | 5,274 |

- Every description is under the 2,048 limit; `invoices` is the closest (119 bytes left, because
  `submit_reading` and `correct` list 23 and 17 argument names). A later action that breaks the limit shortens its
  family's summary or action lines; `app_families_test` enforces it.
- `tools/list` is about 41 KB in family mode against about 65 KB today (54 tools) and about 80 KB with 71 plain
  tools; `APP_BODY_CAP` is 256 KiB.
- Property descriptions are not capped by any client we know; the longest merged one is `pos.category` (444 bytes).
- Lost to the model: the long per-tool descriptions (300 to 1,700 bytes each) are no longer sent. What they said is
  now split between the action line, the property descriptions and the tools' own refusal texts, which already
  state every rule an argument breaks. This is the price of the 2,048-byte cap.

## 8. Transition

- Old names are not callable (decision 5). What a client that cached the old list sees: section 3.5, a tool error
  naming the family and action; nothing runs and nothing is written. Claude reads `tools/list` per
  conversation; ChatGPT needs **Refresh** on the connection (and, in a workspace, an admin refresh); for the
  others see [docs/mcp-clients.md](../../docs/mcp-clients.md).
- Agents and scripts that call tools by name must change in the same release: the invoice reader
  ([reader.md](reader.md) sections naming `submit_invoice_file`, `list_invoice_files_to_read`,
  `submit_invoice_reading`) calls `invoices` with `submit_file`, `list_files`, `submit_reading`; the lead updates
  `reader.md` (task T300-reader is after this). Any private operator script does the same.
- The log is unchanged: replaying an old log with the new binary, and a new log with an old binary, both work.

## 9. Conformance script (task T303-conformance, `tools/mcp-conformance.sh`)

- Header comment: `12 tools (families) over 12 toolsets` (9 over 9 before T302); `TOOLSETS` stays the count of
  toolsets.
- `TOOLS` becomes `FAMILIES` (names of section 5.1 in order) and a new table `ACTIONS = {old tool: (family,
  action)}` with the 54 rows of section 5.2 (71 after T302). `READ_ONLY` = `{'calendar'}`; `DESTRUCTIVE` = every
  family flagged D in 5.1; a new `IDEMPOTENT` = `{'sync', 'money', 'notifications'}`.
- `SNAKE` accepts one word: `^[a-z]+(_[a-z]+)*$`.
- `tcall <tag> <caller> <tool> [arguments]` keeps its signature: when `<tool>` is a key of `ACTIONS` it sends
  `name` = the family and adds `"action":"<action>"` as the first member of the arguments. So the about 180 existing
  calls and their expected texts stay as they are. A new `tcall_raw` sends a name as given.
- New checks: each family's `action` enum equals its `ACTIONS` rows in order; every description is at most 2,048
  characters and has one `- <action> (<old tool>): ` line per action; the top-level `required` is `["action"]`;
  missing `action` and an unknown `action` give the texts of 3.4 with `isError` true; an old name gives the text of
  3.5 and the log does not grow; the `IMMEDIACY` check runs on the family descriptions (the summaries of 5.2 carry
  the words).
- The script's checks of server instructions keep working: the text of 4.3 is shorter than 512 characters.

## 10. Tests T303-mcp writes (`lib/fmt/mcp/tests/`, plan/wave2.md section 9)

A new fixture `tests/famfx.c` builds servers in family mode over two toolsets of `setfx.c`-style tools (tools echo
their arguments as compact JSON and their context label).

1. Plain mode with `families` NULL / `n_families` 0 answers every existing test byte for byte (all existing tests
   pass unchanged apart from the initializers).
2. `tools/list` lists only families, in order, with title, the description of 3.3.1 byte for byte, and the schema of
   3.3.2 byte for byte (a fixture family with a shared property whose uses differ in description, `enum`,
   `minimum`, `maximum`, `default`, plus one property with no description, plus one member with no properties).
3. Union flags: one family per row of 3.3.3 (all read-only; read-only + idempotent; read-only + destructive +
   idempotent + 0; destructive + idempotent only) gives the documented annotations.
4. Incompatible property (type differs; `items` differs) makes `tools/list` a 500 and `tools/call` still works.
5. `tools/call`: the member receives the arguments without `action` (echo shows them, source order, nested values
   and escapes intact, `{}` when only `action`), its own toolset `ctx`, and `admit` gets the member's toolset and
   tool indices (including a family whose actions sit in two toolsets).
6. Missing `arguments`, missing `action`, `action` a number, `action` unknown, `action` `""`: the two texts of 3.4,
   `isError` true, admit not called, tool not called, in both eras.
7. Old tool name: the text of 3.5, admit and tool not called; an unknown name: `-32602`.
8. `arguments` an array or `null`: `-32602` as today.
9. Validity: each rule of 3.2 makes `mcp_handle` return false with `{500, false}` (one test per rule).
10. Limits: a `scratch` exactly too small for the argument rebuild answers 500 and does not call the tool; a big
    argument object made of `\n` escapes (worst case for the 3x bound) is rebuilt and echoed intact; every arena
    size still gives a complete response.
11. Modern era: `Mcp-Name` must name the family; a mismatch with the family name is `-32020`.
12. `handle_fuzz.c` gets a third server in family mode chosen by a bit of the input, with the same assertions.

## 11. Implementation tasks and order

| Task | Paths | Depends on |
|---|---|---|
| **T303-mcp** | `lib/fmt/mcp/` (header, `src/valid.c`, `src/methods.c`, `src/call.c`, a new `src/family.c` for composition and the argument rebuild, `src/internal.h`, `BUCK`, `README.md`, tests); the six other `mcp_server_t` initializers of 3.1 (`, NULL, 0` only) | nothing; can start now, in parallel with wave 3 |
| **T303-club** | `systems/club/root/app/src/{registry.c,registry.h,bind.c,open.c}`, `systems/club/root/app/tests/*` (fixtures, test registries, the tests of 4.4, `BUCK`), `systems/club/root/clubd/tests/loopreg.c`, `systems/club/root/app/README.md` | T303-mcp |
| **T303-conformance** | `tools/mcp-conformance.sh` | the text of this contract; runs against a build with T303-club; can be written in parallel with T303-club |

Order relative to wave 3 (review `/var/tmp/cache/T300-review/review.md`, step 10): **T303 lands before
T302-registry.** T303 needs only today's nine toolsets, and landing first means T302 edits the family-shaped
registry, tests and conformance script once instead of twice. T302-registry then, in addition to what the review
lists: appends the three rows `notifications`, `bank`, `invoices` of section 5 to `app_families` (after appending
the toolsets), adds the 17 rows to the conformance `ACTIONS` table and the three names to `FAMILIES`, and raises
`REGISTERED_FAMILIES` to 12. It does not change the server instructions (4.3). `APP_TOOLS_MAX` 96 stays in T302 as
reviewed (71 actions). If T302 had to land first, it would follow the review as written and T303-club would add the
three wave 3 families itself.

The wave 3 tool tasks (T300-alerttool, T301-banktool, T300-invtool) are unaffected: their tables, descriptions and
texts stay as their contracts say. A table test of theirs that builds an `mcp_server_t` should use designated
initializers so that T303-mcp does not break it.

## 12. Open questions for the lead

1. *Old tool names inside unchanged texts* (descriptions, about 30 output strings, property descriptions such as
   "The id from list_products"). Recommendation: keep them unchanged and keep the old name in parentheses in each
   action line (decision 6); reword the texts only in a later task, together with their tests, if models stumble.
2. *`feedback` actions `request` / `report`* instead of `request_feature` / `report_bug`. Recommendation: keep the
   short verbs; the action lines say "Ask for a new function" and "Report that something ... does not work".
3. *Helpful error for old names (3.5) versus plain "Unknown tool"*. Decided helpful: it costs one lookup, runs
   nothing, and lets clients with a frozen tool list recover. Recommendation: keep.
4. *Where the 2,048-byte cap is enforced.* Recommendation: in the club's tests and the conformance script only, not
   in `mcp` (a library limit would encode one client's current behaviour).
5. *Order T303 before T302-registry* (section 11). Recommendation: yes.

## 13. Implementation notes (T303, phase 2)

Lead rulings: questions 1 to 4 of section 12 accepted as recommended; T303 lands before T302-registry. Deviations
from sections 4.4 and 10, decided while implementing:

- `fx_act` / `fx_act_as` take the other arguments as a whole JSON object (`"{}"` for none) and add `action` as its
  first member, so existing argument texts moved over unchanged.
- `app_families_test` item 5 calls one read action of every family and checks a 200 tool result that is not an
  error, instead of comparing with a direct call of the tool function; the unchanged expected texts of the existing
  app tests (now called through families) cover byte-for-byte equality. Item 6 is covered by `app_write_test`
  (`people`/`add` writes `CLUB_CALLED` with toolset 1, tool 1).
- The family test fixture is `lib/fmt/mcp/tests/famfx.{h,c}` (a `c_library` named `famfx` for the header), used by
  `families_test` and `famcall_test`.
- The conformance script keeps `TOOLSETS`, adds `FAMILIES`, `ACTIONS`, `IDEMPOTENT` and `DESCRIPTION_LIMIT`, and
  calls each of the 54 actions once with `{}` after the catalogue checks.
