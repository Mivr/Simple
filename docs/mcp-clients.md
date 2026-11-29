# Remote MCP server: what Claude, ChatGPT and Gemini need

Scope: a small MCP server written by hand. It speaks plain HTTP/1.1 on localhost behind a TLS-terminating tunnel.
It needs no authentication, serves public read-only data and exposes one or two read-only tools. It must work as a
custom connector in Claude, ChatGPT and the Gemini app.

All sources were read on 2026-11-29. Vendor pages change often; one of them said "Updated: 6 hours ago" when read.

Confidence labels used below:

- **primary**: read in the vendor's or the specification's own page.
- **secondary**: read in a third-party page or an issue report.
- **inferred**: follows from primary sources, but no source states it directly.
- **unverified**: could not be confirmed.

## Short answer

1. Serve one path, for example `/mcp`, that accepts `POST`. Answer every request with `200` and one
   `application/json` object. No SSE, no sessions, no `GET` stream. Answer `GET` and `DELETE` with `405`.
   ([spec-http26], [spec-http25])
2. Speak two protocol eras on that one path. The current specification revision is `2026-07-28`. It has no
   `initialize` handshake and no `ping`; every request carries its version in `_meta` and in headers, and
   `server/discover` is mandatory. Revisions up to `2025-11-25` use the `initialize` handshake. A server may serve
   both. ([spec-versions], [spec-changelog26], [spec-compat])
3. Why both: Gemini supports the specification only up to `2025-11-25` ([g-standards]). Claude connectors can
   connect on `2026-07-28` ([cc-mcp]), and issue reports say Claude opens with `server/discover` and does not
   always fall back cleanly ([gh-1064], [gh-matomo]).
4. Methods to implement: `server/discover`, `tools/list`, `tools/call` (modern era); `initialize`,
   `notifications/initialized`, `ping`, `tools/list`, `tools/call` (legacy era). Everything else gets
   "method not found".
5. No auth means: never answer `401`, never send `WWW-Authenticate`, and return `404` for every
   `/.well-known/oauth-*` and `openid-configuration` path. ([spec-auth26], [claude-auth])
6. Mark every tool `annotations.readOnlyHint: true`. ChatGPT treats a tool without it as a write action
   ([oai-custom]); Google says clients then assume a destructive tool ([g-standards]).
7. Blockers per client:
   - **Claude**: none found. All plans can add a custom connector; Free is limited to one. ([claude-help])
   - **ChatGPT**: custom MCP servers are documented for Business, Enterprise and Edu, with read/fetch access for
     Pro, and "web only". Plus, Go and Free are not listed. ([oai-help])
   - **Gemini**: custom apps exist in the consumer app, but only for users who are 18 or over, in the US, on a
     personal Google Account, in English, with History on. ([g-help]) Whether a server with no auth is accepted in
     that flow is not confirmed.

## Requirements

"Modern" means protocol `2026-07-28`. "Legacy" means `2025-11-25` and earlier.

### Transport

| Requirement | What the server must do | Source | Confidence |
| --- | --- | --- | --- |
| One endpoint | Serve one path that accepts `POST`. Each JSON-RPC message is its own `POST`. | [spec-http26] | primary |
| Response body | For a request, return `Content-Type: application/json` with one JSON object. SSE is the server's choice, per request. Clients must support both. | [spec-http26], [spec-http25] | primary |
| JSON-only is accepted by the clients | Google says the server "can either return a standard application/json payload" or stream. OpenAI's own examples run with `Stateless: true, JSONResponse: true`. | [g-standards], [oai-build] | primary |
| `Accept` | Clients send `Accept: application/json, text/event-stream`. The spec puts this duty on the client. Do not reject on it. | [spec-http26], [g-standards] | primary |
| `GET` | Return `405`. Legacy: the server must return either an SSE stream or `405`. Modern: the `GET` stream is removed and `405` is the stated answer. Google says `405` is "explicitly supported". | [spec-http25], [spec-http26], [g-standards] | primary |
| `Allow` on `405` | Send `Allow: POST`. HTTP requires an `Allow` header in a `405` response. | [rfc9110] | primary |
| `DELETE` | Return `405`. Legacy: `DELETE` ends a session and the server may answer `405`. Modern: sessions are gone and `405` is the stated answer. | [spec-http25], [spec-http26] | primary |
| Notifications | A message without `id` gets `202 Accepted` and no body. | [spec-http26], [spec-http25] | primary |
| Sessions | Do not send `Mcp-Session-Id`. Legacy: a session id is optional ("MAY assign"). Modern: sessions are removed; ignore an incoming `Mcp-Session-Id`. | [spec-http25], [spec-http26], [spec-changelog26] | primary |
| Statelessness | Do not rely on earlier requests or on the connection. | [spec-base26] | primary |
| Batching | Reject a JSON array. Batching was removed in `2025-06-18`. Modern: the body must be a single request or notification. The spec does not name the status; `400` with `-32600` is our choice. | [spec-changelog0618], [spec-http26] | primary (rule), inferred (status) |
| `MCP-Protocol-Version`, legacy | Clients send it after `initialize`. If it is missing, assume `2025-03-26`. If it is invalid or unsupported, answer `400`. | [spec-http25] | primary |
| Headers, modern | Every `POST` carries `MCP-Protocol-Version` and `Mcp-Method`. `tools/call` also carries `Mcp-Name`. Header names are case-insensitive. | [spec-http26] | primary |
| Header checks, modern | If a required header is missing or differs from the body, answer `400` with error `-32020`. A non-ASCII `Mcp-Name` arrives as `=?base64?...?=`; decode before comparing. | [spec-http26] | primary |
| `_meta`, modern | Each request carries `io.modelcontextprotocol/protocolVersion` and `io.modelcontextprotocol/clientCapabilities` in `params._meta`. If one is missing, answer `400` with `-32602`. | [spec-base26] | primary |
| Unsupported version, modern | Answer `400` with `-32022` and `data.supported` listing the versions served. | [spec-compat], [spec-http26] | primary |
| Unknown method, modern | Answer `404` with `-32601`. | [spec-http26] | primary |
| Unknown method, legacy | Answer with JSON-RPC error `-32601`. The spec does not name an HTTP status. | [spec-base25], [jsonrpc] | primary (code), unverified (status) |
| Malformed JSON | Answer with `-32700`. Not valid JSON-RPC: `-32600`. HTTP `400` is our choice. | [jsonrpc], [spec-base26] | primary (codes), inferred (status) |
| Request ids | Echo the id with its type. Ids are strings or integers, never `null`. | [spec-base26] | primary |
| `Origin` | Validate it on every request. If present and invalid, answer `403`. | [spec-http26], [spec-http25] | primary |
| Bind address | When running locally, bind to `127.0.0.1`, not `0.0.0.0`. | [spec-http26] | primary |
| Oversized body | Cap request size. Answer `413`. Not an MCP rule. | [rfc9110] | primary (HTTP), inferred (need) |

### Methods

| Requirement | What the server must do | Source | Confidence |
| --- | --- | --- | --- |
| `server/discover` (modern) | Mandatory. Return `resultType: "complete"`, `supportedVersions`, `capabilities`, `ttlMs`, `cacheScope`. Put name and version in `_meta["io.modelcontextprotocol/serverInfo"]` (SHOULD). `instructions` is optional. | [spec-discover], [spec-cache] | primary |
| `initialize` (legacy) | Return `protocolVersion`, `capabilities`, `serverInfo` with `name` and `version`. `instructions` is optional. | [spec-life25] | primary |
| Version choice (legacy) | If the requested version is supported, return the same one. Otherwise return another supported version, not an error. | [spec-life25] | primary |
| `capabilities` | A tools-only server declares `"tools": {}`. `listChanged` is optional; leave it out. | [spec-tools26] | primary |
| `notifications/initialized` (legacy) | Accept it. Answer `202`, no body. | [spec-life25], [spec-http25] | primary |
| `ping` (legacy) | Answer with an empty result `{}`. `ping` is removed in modern. | [spec-ping], [spec-changelog26] | primary |
| `tools/list` | Return `tools`, an array. Modern adds `resultType`, `ttlMs` (integer, at least 0) and `cacheScope` (`"public"` or `"private"`). Keep the order stable. | [spec-tools26], [spec-cache] | primary |
| Tool definition | `name`; optional `title` and `description`; `inputSchema`, a JSON Schema object with `"type": "object"`; optional `annotations`. For no parameters use `{"type":"object","additionalProperties":false}`. | [spec-tools26], [spec-schema] | primary |
| Tool names | Use 1 to 128 characters from `A-Z a-z 0-9 _ - .` (SHOULD). Claude's directory review asks for 64 or fewer. | [spec-tools26], [claude-review] | primary |
| `readOnlyHint` | Set `annotations.readOnlyHint: true` on read-only tools. Its default is `false`. | [spec-schema], [oai-custom], [g-standards] | primary |
| `tools/call` result | Return `content`, an array. A text block is `{"type":"text","text":"..."}`. `isError` is an optional boolean. Modern adds `resultType: "complete"`. | [spec-tools26], [spec-schema] | primary |
| `structuredContent` | Optional. If used, also put the same JSON as text in `content`. Legacy: it must be an object. Google's platform does not support it yet; it reads text. | [spec-tools26], [spec-tools25], [g-standards] | primary |
| Unknown tool | JSON-RPC error `-32602`. | [spec-tools26], [spec-tools25] | primary |
| Tool failure | A result with `isError: true` and a text explanation. Not a JSON-RPC error. | [spec-tools26] | primary |

### No authentication

| Requirement | What the server must do | Source | Confidence |
| --- | --- | --- | --- |
| Auth is optional | Nothing. "Authorization is OPTIONAL for MCP implementations." | [spec-auth26], [spec-auth25] | primary |
| Never `401` | Do not answer `401` and do not send `WWW-Authenticate`. Claude starts sign-in only on a `401` with that header. | [claude-auth], [claude-lazy] | primary |
| Well-known paths | Return `404` for `/.well-known/oauth-protected-resource`, the same with the endpoint path appended, `/.well-known/oauth-authorization-server` and `/.well-known/openid-configuration`. Never a `200` page, a redirect or a `5xx`. Claude names these paths as the ones it probes when it looks for OAuth settings. | [claude-auth], [claude-trouble], [spec-auth25] | primary (paths), inferred (404 is right for no auth) |
| Old default endpoints | Return `404` for `/authorize`, `/token` and `/register`. The `2025-03-26` revision told clients to fall back to them when metadata is missing. | [spec-auth0326] | primary (paths), inferred (404) |
| Claude | Supports "No authentication (authless server)" by default. In the add dialog choose "No sign in". | [claude-auth], [claude-help] | primary |
| ChatGPT | Offers "No authentication" in the add dialog. A tool may also declare `_meta.securitySchemes: [{"type":"noauth"}]`; this is optional. | [oai-custom], [oai-auth] | primary |
| Gemini | Not stated for custom apps. The developer console for registered apps has a "No" answer to "Does your server require authorization?". | [g-help], [g-console] | primary (console), unverified (custom apps) |

## Wire reference

Modern request, as the spec shows it:

```http
POST /mcp HTTP/1.1
Content-Type: application/json
Accept: application/json, text/event-stream
MCP-Protocol-Version: 2026-07-28
Mcp-Method: tools/call
Mcp-Name: list_upcoming_events

{"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"list_upcoming_events","arguments":{},
 "_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28",
          "io.modelcontextprotocol/clientInfo":{"name":"ExampleClient","version":"1.0.0"},
          "io.modelcontextprotocol/clientCapabilities":{}}}}
```

`server/discover` result ([spec-discover]):

```json
{"jsonrpc":"2.0","id":"discover-1","result":{
  "resultType":"complete",
  "supportedVersions":["2026-07-28","2025-11-25","2025-06-18","2025-03-26"],
  "capabilities":{"tools":{}},
  "_meta":{"io.modelcontextprotocol/serverInfo":{"name":"example-server","version":"1.0.0"}},
  "ttlMs":3600000,"cacheScope":"public"}}
```

`initialize` result ([spec-life25]):

```json
{"jsonrpc":"2.0","id":1,"result":{
  "protocolVersion":"2025-11-25",
  "capabilities":{"tools":{}},
  "serverInfo":{"name":"example-server","version":"1.0.0"}}}
```

`tools/list` result. The modern era adds the three marked fields ([spec-tools26], [spec-cache]):

```json
{"jsonrpc":"2.0","id":2,"result":{
  "tools":[{"name":"list_upcoming_events","title":"Upcoming events",
            "description":"Use this to list upcoming public events.",
            "inputSchema":{"type":"object","additionalProperties":false},
            "annotations":{"readOnlyHint":true,"openWorldHint":false}}],
  "resultType":"complete","ttlMs":300000,"cacheScope":"public"}}
```

`tools/call` result. The modern era adds `resultType` ([spec-tools26]):

```json
{"jsonrpc":"2.0","id":3,"result":{
  "content":[{"type":"text","text":"[{\"title\":\"Example\",\"starts\":\"2026-12-05T20:00:00Z\"}]"}],
  "isError":false,"resultType":"complete"}}
```

Errors ([spec-base26], [spec-compat], [spec-http26]):

| Case | HTTP | JSON-RPC code |
| --- | --- | --- |
| Malformed JSON | 400 (our choice) | -32700 |
| Not a JSON-RPC message, or a batch | 400 (our choice) | -32600 |
| Unknown method, modern | 404 | -32601 |
| Unknown method, legacy | not specified | -32601 |
| Unknown tool | not specified | -32602 |
| Required `_meta` field missing, modern | 400 | -32602 |
| Header missing or different from body, modern | 400 | -32020 |
| Unsupported protocol version, modern | 400 | -32022, with `data.supported` |

Choosing the era for a request. This order is our reading of the dual-era rule in [spec-compat]: "A request
carrying modern per-request `_meta` is served statelessly according to this revision. An `initialize` request
selects legacy semantics." (inferred)

1. Not `POST`: `405`.
2. Body is not JSON, is an array, or is not a JSON-RPC message: `400`.
3. No `id`: `202`, no body.
4. Method is `initialize`: legacy handshake.
5. `params._meta` has `io.modelcontextprotocol/protocolVersion`, or the `MCP-Protocol-Version` header is not a
   legacy version: modern rules, including the header checks.
6. Otherwise: legacy rules.

## Claude

Sources: [claude-help], [claude-add], [claude-build], [claude-auth], [claude-test], [claude-trouble],
[claude-start]. All primary unless marked.

**Plans.** Custom connectors are available on Free, Pro, Max, Ultra, Team and Enterprise. Free users are limited to
one custom connector. On Team and Enterprise an Owner adds the connector for the organization. ([claude-help])

**Add it (Free, Pro, Max, Ultra).** ([claude-help], [claude-add])

1. On the web, go to **Customize > Connectors**.
2. Click **+ Add**, then **Add custom connector**.
3. Enter a name.
4. Enter the server URL with its path, for example `https://mcp.example.com/mcp`. Click **Continue**.
5. Review the detected authentication settings. Under **Authentication** choose **No sign in**. Click **Add**.
6. In a chat, press **+**, then **Connectors**, and switch the connector on.

Changing the URL later means removing the connector and adding it again. ([claude-add])

**Mobile.** "A connected connector is available in your conversations on the web, desktop, and mobile."
([claude-start]) The add steps are written for the web. Whether the mobile apps can add one is not stated.

**Where requests come from.** Claude connects from Anthropic's cloud for every client, including the mobile apps.
The server must be reachable from the public internet. ([claude-help])

**URL and network limits.**

- HTTPS on port 443 only. Claude cannot connect to a URL with another port. ([claude-help])
- IPv4 only. The hostname needs a public `A` record, and every resolved address must be globally routable.
  ([claude-trouble])
- Do not register a URL that redirects to another host. ([claude-trouble])
- A CDN, WAF, bot rule or rate limiter that blocks Anthropic's traffic makes the connection fail before the server
  sees it. ([claude-trouble])
- Outbound IPv4 ranges when read: `160.79.104.0/21` and `153.61.208.0/20`. ([anthropic-ip])

**Limits.** Tool results up to about 150,000 characters. 240 seconds per tool call. ([claude-build])

**Transport and features.** Streamable HTTP is the one to use. The older HTTP+SSE transport still works and is
being deprecated. Claude supports tools, prompts and resources, and text and image tool results. It does not
support resource subscriptions or sampling. ([claude-build])

**Protocol version.**

- The connector pages name versions only for authorization: `2025-03-26`, `2025-06-18`, `2025-11-25`.
  ([claude-build])
- The Claude Code page says claude.ai connectors can be "connected on protocol revision 2026-07-28". ([cc-mcp])
- A report in Anthropic's connector issue tracker logged this unauthenticated traffic from Claude:
  `server/discover`, `initialize`, `tools/list`, `tools/call`. It says Claude sends `server/discover` with
  `Mcp-Protocol-Version: 2026-07-28`, and that after a `-32601` answer to `server/discover` Claude never called
  `tools/list`. An Anthropic collaborator closed the issue and named "answers `server/discover`" as part of the
  fix. ([gh-1064], secondary)
- Other projects report the same: a server that rejects `2026-07-28` fails with Claude. ([gh-matomo],
  [gh-sparky], [gh-coolify], secondary)

**Client identity.** `clientInfo.name` varies: `claude-ai`, `Anthropic`, `claude-code`. Do not gate on it.
([claude-test])

**Quirks.**

- "Strict `Origin`-header validation: an overly strict check rejects Anthropic's requests." ([claude-test])
- A server whose DNS-rebinding check accepts only `localhost` in `Host` answers `403` behind a tunnel.
  ([claude-test])
- Directory review, not custom connectors, requires a `title` and the right hint on every tool. ([claude-review])
- How and when Claude re-reads the tool list is not documented in the pages read. (unverified)

## ChatGPT

Sources: [oai-help], [oai-custom], [oai-connect], [oai-quick], [oai-build], [oai-mcp], [oai-ip]. All primary
unless marked.

**Plans.** "Custom MCP server connections and full MCP support are available for ChatGPT Business and
Enterprise/Edu customers on ChatGPT web." "Pro users can connect custom MCP servers with read/fetch permissions."
In Business workspaces only admins and owners can create them. Plus, Go and Free are not mentioned. ([oai-help])
Third-party guides disagree about Plus. (secondary, conflicting)

**Add it.** Developer Mode is no longer needed. ([oai-help], [oai-custom], [oai-quick])

1. On the web, go to **Plugins** (`chatgpt.com/plugins`).
2. Select the plus button, then **Add custom MCP server**.
3. Enter a name and, if you like, a description.
4. Under **Connection**, enter the server URL including the `/mcp` path.
5. Under **Authentication**, select **No authentication**.
6. Tick **I understand and want to continue**.
7. Select **Create as a plugin**. Check the tools it found.
8. Open the plugin in your personal plugins and install it.
9. In a new chat, type `@` and pick the plugin. The quickstart does this in the **Work** tab.

**Mobile.** "Can I connect custom MCP servers on mobile? No - web only." ([oai-help]) "Access: Use ChatGPT on the
web." ([oai-custom]) No page read says that a plugin made from a custom server can be used in the mobile apps.
(unverified)

**URL.** A public HTTPS endpoint, typically at `/mcp`, with Streamable HTTP. A development tunnel is acceptable for
testing. ([oai-connect]) "Supported MCP protocols: SSE and streaming HTTP." ([oai-custom])

**`search` and `fetch`.** Not required. "Custom MCP servers do not require `search`/`fetch` tools." ([oai-custom],
[oai-help]) They matter only for company knowledge and deep research. ([oai-mcp], [oai-build])

**Read-only detection.** "We respect the `readOnlyHint` tool annotation. Tools without this hint are treated as
write actions." Write actions ask for confirmation by default. ([oai-custom]) Pro accounts get read/fetch access
only ([oai-help]), so the hint decides whether a tool is usable there. (inferred)

**Tool list refresh.** Not automatic. After a change, open the connection in Plugins and select **Refresh**, then
start a new chat. ([oai-connect]) In a workspace, ChatGPT uses a frozen snapshot of the tools until an admin
refreshes it. ([oai-help])

**Server instructions.** The `instructions` field is used. "Keep the first 512 characters self-contained."
([oai-custom])

**Protocol version.** OpenAI's examples are stateless servers with JSON responses. ([oai-build]) For its MCP Events
feature, OpenAI says ChatGPT works "over Streamable HTTP using `initialize`, or over MCP 2.0 HTTP (protocol version
`2026-07-28`)". ([oai-events]) Which version ChatGPT sends to a plain tools server is not stated. One third-party
note from September 2026 says ChatGPT still used `initialize`. ([gh-credent], secondary)

**IP ranges.** Published as JSON for "ChatGPT connectors". The list changes. ([oai-ip])

**Not documented in the pages read:** tool call timeout, result size limit, user agent. (unverified)

## Gemini app

Sources: [g-help], [g-devmode], [g-devmode-use], [g-standards], [g-flow], [g-console], [g-oauth]. All primary
unless marked.

**Is it available?** Yes, with conditions. The Gemini Apps Help page "Connect & manage custom apps for Gemini Apps"
describes adding a custom app by its MCP server URL. ([g-help])

**Conditions.** ([g-help])

- 18 or over and in the US.
- A personal Google Account. Work and school accounts cannot use it for now.
- History on. Custom apps are unavailable when it is off.
- English only.
- Only in the Gemini web app and the Gemini mobile app.
- No paid plan is mentioned.

A user outside the US cannot add a custom app. This doc's author could not test the flow.

**Add it.** "You can only connect custom apps in the Gemini web app. Once connected, they're available on both the
Gemini mobile app and Gemini web app." ([g-help])

1. On a computer, go to `gemini.google.com`.
2. Click **Settings**, then **Connected Apps**.
3. Under **Custom apps**, use the "Add a custom app link to get started" field, or click **Add a custom app**.
4. Enter the MCP server URL. Click **Next**.
5. Follow the on-screen steps.
6. In a prompt, type `@` and select the app to make sure Gemini uses it.

The help page mentions credentials only for servers without Dynamic Client Registration. It does not describe a
server with no auth at all. ([g-help])

**Developer Mode.** `gemini.google.com/devmode` connects an HTTPS MCP endpoint as a custom app and shows the live
JSON-RPC traffic, status codes and parsed tool schemas. **Sync schema** re-fetches `tools/list`.
([g-devmode], [g-devmode-use])

**Protocol.** ([g-standards])

- "Supports the Model Context Protocol (MCP) specification up to version 2025-11-25. Newer specification releases
  are not yet supported."
- Streamable HTTP only. The old HTTP+SSE transport is not supported.
- All requests (`initialize`, `tools/list`, `tools/call`) go to one URL by `POST`, with
  `Accept: application/json, text/event-stream`.
- Returning `405` for `GET` is supported.
- `structuredContent` is not supported yet. Put JSON in a text block.
- Omitting `readOnlyHint` makes clients assume a destructive tool.
- For registered apps the tool list is a snapshot taken at registration. Dynamic schema changes are not allowed.

**Identity and network.** Requests carry `User-Agent: Google`. ([g-flow]) Google lists outbound CIDR blocks to
allowlist and expects HTTPS on port 443. ([g-standards])

**Writes.** "Currently, Gemini requires manual confirmation for any write actions." ([g-help])

**Not documented in the pages read:** tool call timeout and result size as numbers. Google only says the platform
"enforces guardrails around context window limits, execution latency, and model reasoning steps".
([g-standards])

## Behind a tunnel: Origin, Host and DNS rebinding

**What the spec says.** "Servers MUST validate the `Origin` header on all incoming connections to prevent DNS
rebinding attacks." If the header is present and invalid, answer `403`. Bind to `127.0.0.1` when running locally.
([spec-http26], [spec-http25]) The spec does not define which origins are valid. That is the server's policy.

**What this means here.**

- The clients call from their own back ends, not from a browser. None of the vendor pages read says which `Origin`
  value, if any, their back end sends. (unverified)
- Claude's docs warn that a strict `Origin` check can reject Anthropic's requests. ([claude-test])
- Suggested policy: accept a request with no `Origin`. If `Origin` is present, accept it only when it is on a
  short allowlist; otherwise `403`. Before enforcing, log the `Origin` values that real clients send. (inferred)
- The rebinding risk is small for this server: the data is public and read-only. The check still costs little and
  the spec requires it. (inferred)

**Host header.** The spec's transport page does not require a `Host` check. SDKs add one. Claude's docs describe
the failure: a server that accepts only `localhost` in `Host` returns `403` when the request arrives with the
tunnel's hostname. ([claude-test]) OpenAI says to keep Host validation on and allow the exact deployment hostname.
([oai-mcp]) So accept the public hostname and the loopback names. Cloudflare Tunnel has an `httpHostHeader`
setting that "sets the HTTP Host header on requests sent to the local service"; its default is empty.
([cf-origin]) What the origin sees by default is not stated there; expect the public hostname. (unverified)

**Other tunnel facts.**

- `cloudflared` "performs chunked transfer encoding when transferring data over HTTP/1.1" unless
  `disableChunkedEncoding` is set. A hand-written server must parse `Transfer-Encoding: chunked` request bodies,
  or that option must be on. ([cf-origin]) When exactly it chunks is not stated. (unverified)
- Cloudflare's default Proxy Read Timeout is 125 seconds. A slower origin response becomes error 524.
  ([cf-524]) That is shorter than Claude's 240 seconds, so the tunnel is the tighter limit.
- The tunnel provides HTTPS on port 443, which Claude requires. ([claude-help])
- Claude's docs name Cloudflare Tunnel as a way to expose a local server for testing. ([claude-test])
- Bot and WAF rules on the public hostname can block the clients. ([claude-trouble])

## Open or conflicting points

1. **Claude's protocol version is not in its connector docs.** The connector pages name only authorization
   versions. The Claude Code page and several issue reports point to `2026-07-28` with `server/discover` first.
   The reports also say fallback to `initialize` is unreliable when a server answers `server/discover` with a
   JSON-RPC error. Serving both eras avoids the question. ([claude-build], [cc-mcp], [gh-1064])
2. **ChatGPT's protocol version for plain tool servers is not documented.** ([oai-events], [gh-credent])
3. **ChatGPT plans.** OpenAI lists Business, Enterprise, Edu and, read-only, Pro. Plus, Go and Free are absent.
   Third-party guides conflict. Treat consumer plans below Pro as unsupported until tested. ([oai-help])
4. **ChatGPT on mobile.** OpenAI says connecting is web only. Whether an installed custom plugin runs in the mobile
   apps is not stated. This conflicts with the goal "add on web, use on mobile". ([oai-help], [oai-custom])
5. **Gemini and servers with no auth.** The help page for custom apps talks only about OAuth client registration.
   The developer console accepts servers without authorization. No source confirms the custom-app flow accepts
   one. ([g-help], [g-console])
6. **Gemini is limited to the US, English and personal accounts.** ([g-help])
7. **Gemini rejects newer protocol versions; Claude prefers the newest.** One server must speak both.
   ([g-standards], [gh-1064])
8. **`Origin` values sent by the three clients are unknown.** The spec demands validation; Claude warns against
   strict validation. ([spec-http26], [claude-test])
9. **Error `id` when the request could not be parsed.** JSON-RPC 2.0 says the `id` "MUST be Null". The MCP
   transport text says "an error response that has no `id`", and the MCP schema types `id` as string or number.
   The conformance script accepts both. ([jsonrpc], [spec-http26], [spec-base26])
10. **HTTP status for JSON-RPC errors.** Fixed only for the modern cases in the table above. For legacy errors,
    and for an unknown tool in either era, the spec names no status. ([spec-http26], [spec-http25])
11. **Mixing modern fields into legacy results.** The legacy `Result` type allows extra keys, so `resultType`,
    `ttlMs` and `cacheScope` could be sent in both eras. Not tested against any client. ([spec-schema25])
12. **Tool list refresh.** ChatGPT: manual. Gemini: manual in Developer Mode, snapshot for registered apps.
    Claude: not documented. Whether any client honours `ttlMs` is unknown. ([oai-connect], [g-devmode-use])
13. **Timeouts and size limits.** Only Claude publishes numbers. ([claude-build])
14. **User agents.** Only Google documents one. One third-party report names `Claude-User` for Claude; it could
    not be opened. (unverified)
15. **Tunnel details.** The default `Host` seen by the origin and the conditions for chunked request bodies are
    not spelled out. ([cf-origin])

## Conformance script

`tools/mcp-conformance.sh <base-url>` runs these checks against a server, for example
`tools/mcp-conformance.sh http://127.0.0.1:8080/mcp`. It needs bash, curl and python3 only.

It sends the auth-discovery probes, the modern conversation (`server/discover`, `tools/list`, `tools/call` of the
first tool with `{}`), the legacy conversation (`initialize`, `notifications/initialized`, `ping`, `tools/list`,
`tools/call`), then unknown methods, an unknown tool, header mismatches, malformed JSON, a batch, `GET`, `DELETE`,
a foreign `Origin`, a chunked body and an oversized body. It prints one `PASS` or `FAIL` line per check and exits
non-zero on any failure. `WARN` lines are advice.

Settings: `MCP_ERAS` (`both`, `legacy`, `modern`), `MCP_TIMEOUT`, `MCP_OVERSIZE_BYTES`, `MCP_ALLOW_ANY_ORIGIN`,
`MCP_SKIP_CHUNKED`, `MCP_PUBLIC_HOST`.

Limits of the script:

- It was syntax-checked and run against a throwaway mock. It was not run against the real server or against any
  of the three clients.
- Where the spec names no status code, the script accepts several. Where this document made a choice (`400` for
  malformed input, `413` for oversized bodies, `404` for well-known paths), the script enforces that choice.
- A pass does not prove that a client connects. Only a test in each client does.

## Sources

Specification:

- [spec-versions]: current revision and negotiation.
- [spec-changelog26]: changes in `2026-07-28`.
- [spec-http26]: Streamable HTTP, `2026-07-28`.
- [spec-compat]: versioning and backward compatibility.
- [spec-base26]: messages, error codes, `_meta`, statelessness.
- [spec-discover], [spec-tools26], [spec-cache], [spec-auth26], [spec-schema]: `2026-07-28` pages and schema.
- [spec-http25], [spec-life25], [spec-ping], [spec-tools25], [spec-auth25], [spec-base25], [spec-schema25]:
  `2025-11-25`.
- [spec-changelog0618]: batching removed. [spec-auth0326]: default OAuth endpoints.
- [jsonrpc], [rfc9110].

Clients and tunnel: [claude-help], [claude-add], [claude-start], [claude-build], [claude-auth], [claude-lazy],
[claude-test], [claude-trouble], [claude-review], [anthropic-ip], [cc-mcp], [oai-help], [oai-custom],
[oai-connect], [oai-quick], [oai-build], [oai-auth], [oai-mcp], [oai-events], [oai-ip], [g-help], [g-devmode],
[g-devmode-use], [g-standards], [g-flow], [g-console], [g-oauth], [cf-origin], [cf-524].

Secondary: [gh-1064], [gh-matomo], [gh-sparky], [gh-coolify], [gh-credent].

[spec-versions]: https://modelcontextprotocol.io/specification/versioning
[spec-changelog26]: https://modelcontextprotocol.io/specification/2026-07-28/changelog
[spec-http26]: https://modelcontextprotocol.io/specification/2026-07-28/basic/transports/streamable-http
[spec-compat]: https://modelcontextprotocol.io/specification/2026-07-28/basic/versioning
[spec-base26]: https://modelcontextprotocol.io/specification/2026-07-28/basic/index
[spec-discover]: https://modelcontextprotocol.io/specification/2026-07-28/server/discover
[spec-tools26]: https://modelcontextprotocol.io/specification/2026-07-28/server/tools
[spec-cache]: https://modelcontextprotocol.io/specification/2026-07-28/server/utilities/caching
[spec-auth26]: https://modelcontextprotocol.io/specification/2026-07-28/basic/authorization/index
[spec-schema]: https://github.com/modelcontextprotocol/modelcontextprotocol/blob/main/schema/2026-07-28/schema.ts
[spec-http25]: https://modelcontextprotocol.io/specification/2025-11-25/basic/transports
[spec-life25]: https://modelcontextprotocol.io/specification/2025-11-25/basic/lifecycle
[spec-ping]: https://modelcontextprotocol.io/specification/2025-11-25/basic/utilities/ping
[spec-tools25]: https://modelcontextprotocol.io/specification/2025-11-25/server/tools
[spec-auth25]: https://modelcontextprotocol.io/specification/2025-11-25/basic/authorization
[spec-base25]: https://modelcontextprotocol.io/specification/2025-11-25/basic/index
[spec-schema25]: https://github.com/modelcontextprotocol/modelcontextprotocol/blob/main/schema/2025-11-25/schema.ts
[spec-changelog0618]: https://modelcontextprotocol.io/specification/2025-06-18/changelog
[spec-auth0326]: https://modelcontextprotocol.io/specification/2025-03-26/basic/authorization
[jsonrpc]: https://www.jsonrpc.org/specification
[rfc9110]: https://www.rfc-editor.org/rfc/rfc9110.html
[claude-help]: https://support.claude.com/en/articles/11175166-get-started-with-custom-connectors-using-remote-mcp
[claude-add]: https://claude.com/docs/connectors/custom/add-unlisted
[claude-start]: https://claude.com/docs/connectors/getting-started
[claude-build]: https://claude.com/docs/connectors/building
[claude-auth]: https://claude.com/docs/connectors/building/authentication
[claude-lazy]: https://claude.com/docs/connectors/building/lazy-authentication
[claude-test]: https://claude.com/docs/connectors/building/testing
[claude-trouble]: https://claude.com/docs/connectors/building/troubleshooting
[claude-review]: https://claude.com/docs/connectors/building/review-criteria
[anthropic-ip]: https://platform.claude.com/docs/en/api/ip-addresses
[cc-mcp]: https://code.claude.com/docs/en/mcp
[oai-help]: https://help.openai.com/en/articles/12584461-connecting-custom-mcp-servers-in-chatgpt
[oai-custom]: https://developers.openai.com/api/docs/guides/custom-mcp-server
[oai-connect]: https://developers.openai.com/plugins/deploy/connect-chatgpt
[oai-quick]: https://developers.openai.com/plugins/quickstart
[oai-build]: https://developers.openai.com/plugins/build/mcp-server
[oai-auth]: https://developers.openai.com/plugins/build/auth
[oai-mcp]: https://developers.openai.com/api/docs/mcp
[oai-events]: https://developers.openai.com/plugins/build/mcp-events
[oai-ip]: https://developers.openai.com/api/docs/guides/ip-addresses
[g-help]: https://support.google.com/gemini/answer/17209137?hl=en
[g-devmode]: https://developers.google.com/connected-apps/mcp/dev-mode
[g-devmode-use]: https://developers.google.com/connected-apps/mcp/dev-mode/usage
[g-standards]: https://developers.google.com/connected-apps/mcp/server-optimization
[g-flow]: https://developers.google.com/connected-apps/mcp/mcp-flow
[g-console]: https://developers.google.com/connected-apps/gpc/perform-the-steps
[g-oauth]: https://developers.google.com/connected-apps/mcp/oauth
[cf-origin]: https://developers.cloudflare.com/cloudflare-one/networks/connectors/cloudflare-tunnel/configure-tunnels/origin-parameters/
[cf-524]: https://developers.cloudflare.com/support/troubleshooting/http-status-codes/cloudflare-5xx-errors/error-524/
[gh-1064]: https://github.com/anthropics/claude-ai-mcp/issues/1064
[gh-matomo]: https://github.com/matomo-org/plugin-McpServer/issues/91
[gh-sparky]: https://github.com/CodeWithCJ/SparkyFitness/issues/2155
[gh-coolify]: https://github.com/coollabsio/coolify/issues/12071
[gh-credent]: https://github.com/openmobilehub/credentagent/pull/201
