#!/usr/bin/env bash
# mcp-conformance.sh - black-box checks for a minimal, authless, tools-only
# MCP server that speaks Streamable HTTP and answers every POST with plain
# application/json.
#
# Usage:
#   mcp-conformance.sh <base-url>        e.g. http://127.0.0.1:8080/mcp
#
# It plays the conversation a chat client would: auth-discovery probes, the
# 2026-07-28 stateless flow (server/discover, tools/list, tools/call), the
# 2025-11-25 handshake flow (initialize, notifications/initialized, ping,
# tools/list, tools/call), then error and transport cases. It prints one
# PASS/FAIL line per check and exits non-zero if any check failed.
# WARN lines are advice and do not change the exit code.
#
# Needs only bash, curl and python3 (standard library). The rules behind each
# check, with source links, are in docs/mcp-clients.md.
#
# Environment:
#   MCP_ERAS=both|legacy|modern   which protocol eras the server claims (default both)
#   MCP_TIMEOUT=15                per-request timeout in seconds
#   MCP_OVERSIZE_BYTES=8388608    size of the oversized request body
#   MCP_ALLOW_ANY_ORIGIN=1        skip the "foreign Origin gets 403" check
#   MCP_SKIP_CHUNKED=1            skip the chunked request body check
#   MCP_PUBLIC_HOST=name          also send "Host: name", as a tunnel would
#
# Exit codes: 0 all checks passed, 1 at least one FAIL, 2 usage or setup error.

set -u
set -o pipefail

if [ $# -ne 1 ] || [ -z "${1:-}" ]; then
  printf 'usage: %s <base-url>   (for example http://127.0.0.1:8080/mcp)\n' "${0##*/}" >&2
  exit 2
fi
URL=$1
ERAS=${MCP_ERAS:-both}
TIMEOUT=${MCP_TIMEOUT:-15}
OVERSIZE=${MCP_OVERSIZE_BYTES:-8388608}

case $ERAS in
  both|legacy|modern) ;;
  *) printf 'MCP_ERAS must be both, legacy or modern\n' >&2; exit 2 ;;
esac
for tool in curl python3; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    printf '%s is required but was not found\n' "$tool" >&2
    exit 2
  fi
done

MODERN_VERSION=2026-07-28
LEGACY_VERSION=2025-11-25

# --------------------------------------------------------------------------
# Python helper. All JSON and header parsing happens here.
# --------------------------------------------------------------------------
read -r -d '' PY <<'PYEOF'
import base64, json, re, shutil, sys, tempfile
from urllib.parse import urlsplit

DATE = re.compile(r'^\d{4}-\d{2}-\d{2}$')
NAME = re.compile(r'^[A-Za-z0-9_.-]{1,128}$')
CLAUDE_RESULT_LIMIT = 150000


def headers(path):
    try:
        raw = open(path, 'rb').read().decode('iso-8859-1')
    except OSError:
        return {}
    blocks = [b for b in re.split(r'\r?\n\r?\n', raw) if b.strip()]
    out = {}
    if blocks:
        for line in blocks[-1].splitlines()[1:]:
            if ':' in line:
                key, value = line.split(':', 1)
                out[key.strip().lower()] = value.strip()
    return out


def nonfinite(token):
    raise ValueError('%s is not valid JSON' % token)


def load(body, hdr):
    raw = open(body, 'rb').read()
    if not raw.strip():
        raise ValueError('empty response body')
    text = raw.decode('utf-8')
    ctype = headers(hdr).get('content-type', '').lower()
    if ctype.startswith('text/event-stream'):
        events, cur = [], []
        for line in text.splitlines():
            if line.startswith('data:'):
                data = line[5:]
                cur.append(data[1:] if data.startswith(' ') else data)
            elif line == '' and cur:
                events.append('\n'.join(cur))
                cur = []
        if cur:
            events.append('\n'.join(cur))
        msgs = [json.loads(e, parse_constant=nonfinite) for e in events if e.strip()]
        final = [m for m in msgs if isinstance(m, dict) and ('result' in m or 'error' in m)]
        if not final:
            raise ValueError('SSE stream carried no JSON-RPC response')
        return final[-1]
    return json.loads(text, parse_constant=nonfinite)


def isint(x):
    return isinstance(x, int) and not isinstance(x, bool)


def isstr(x):
    return isinstance(x, str)


def isobj(x):
    return isinstance(x, dict)


def islist(x):
    return isinstance(x, list)


def short(value):
    text = json.dumps(value, ensure_ascii=True)
    return text if len(text) <= 300 else text[:300] + '...'


def scope(msg):
    is_obj = isinstance(msg, dict)
    return {
        'd': msg,
        'r': msg.get('result') if is_obj else None,
        'e': msg.get('error') if is_obj else None,
        'isint': isint, 'isstr': isstr, 'isobj': isobj, 'islist': islist,
        'DATE': DATE, 'NAME': NAME,
    }


def cmd_chk(body, hdr, expr):
    try:
        msg = load(body, hdr)
    except Exception as exc:
        print('unreadable body: %s' % exc)
        return 1
    try:
        ok = eval(expr, scope(msg))
    except Exception as exc:
        print('%s while checking; got %s' % (type(exc).__name__, short(msg)))
        return 1
    if ok:
        return 0
    print('got %s' % short(msg))
    return 1


def cmd_get(body, hdr, expr):
    try:
        value = eval(expr, scope(load(body, hdr)))
    except Exception:
        return 1
    if value is None:
        return 1
    print(value)
    return 0


def cmd_hdr(path, name):
    print(headers(path).get(name.lower(), ''))
    return 0


def cmd_urlparts(url):
    parts = urlsplit(url)
    if parts.scheme not in ('http', 'https') or not parts.netloc:
        return 1
    path = parts.path.rstrip('/')
    print('%s://%s' % (parts.scheme, parts.netloc))
    print(path)
    return 0


def cmd_tmpdir():
    print(tempfile.mkdtemp(prefix='mcp-conformance.'))
    return 0


def cmd_rmtree(path):
    shutil.rmtree(path, ignore_errors=True)
    return 0


def cmd_gen(size, path):
    size = int(size)
    head = b'{"jsonrpc":"2.0","id":99,"method":"tools/list","params":{"pad":"'
    tail = b'"}}'
    with open(path, 'wb') as out:
        out.write(head)
        left = max(0, size - len(head) - len(tail))
        chunk = b'A' * 65536
        while left > 0:
            n = min(left, len(chunk))
            out.write(chunk[:n])
            left -= n
        out.write(tail)
    return 0


def cmd_jstr(value):
    print(json.dumps(value))
    return 0


def cmd_mcpname(value):
    plain = all(0x20 <= ord(c) <= 0x7e for c in value)
    sentinel = value.startswith('=?base64?') and value.endswith('?=')
    if plain and value == value.strip() and not sentinel:
        print(value)
    else:
        print('=?base64?%s?=' % base64.b64encode(value.encode('utf-8')).decode('ascii'))
    return 0


def emit(kind, name, detail=''):
    print('%s\t%s\t%s' % (kind, name, detail.replace('\t', ' ').replace('\n', ' ')))


def cmd_tools(body, hdr, era):
    label = '[%s] tools/list' % era
    try:
        msg = load(body, hdr)
        tools = msg['result']['tools']
    except Exception as exc:
        emit('F', label + ' returns result.tools', str(exc))
        return 0
    if not islist(tools) or not tools:
        emit('F', label + ' returns a non-empty tools array', 'got %s' % short(tools))
        return 0
    emit('P', label + ' returns a non-empty tools array (%d)' % len(tools))
    bad, advice, seen = [], [], set()
    for i, tool in enumerate(tools):
        if not isobj(tool):
            bad.append('tools[%d] is not an object' % i)
            continue
        name = tool.get('name')
        tag = name if isstr(name) else 'tools[%d]' % i
        if not isstr(name) or not NAME.match(name):
            bad.append('%s: name must match [A-Za-z0-9_.-]{1,128}' % tag)
        elif name in seen:
            bad.append('%s: duplicate name' % tag)
        else:
            seen.add(name)
            if len(name) > 64:
                advice.append('%s: name is longer than 64 characters' % tag)
        schema = tool.get('inputSchema')
        if not isobj(schema) or schema.get('type') != 'object':
            bad.append('%s: inputSchema must be an object with "type":"object"' % tag)
        if 'outputSchema' in tool and not isobj(tool['outputSchema']):
            bad.append('%s: outputSchema must be an object' % tag)
        if 'title' in tool and not isstr(tool['title']):
            bad.append('%s: title must be a string' % tag)
        desc = tool.get('description')
        if desc is None or desc == '':
            advice.append('%s: no description; the model has nothing to choose the tool by' % tag)
        elif not isstr(desc):
            bad.append('%s: description must be a string' % tag)
        ann = tool.get('annotations')
        if ann is not None and not isobj(ann):
            bad.append('%s: annotations must be an object' % tag)
            ann = None
        for hint in ('readOnlyHint', 'destructiveHint', 'idempotentHint', 'openWorldHint'):
            if ann and hint in ann and not isinstance(ann[hint], bool):
                bad.append('%s: annotations.%s must be a boolean' % (tag, hint))
        if not ann or ann.get('readOnlyHint') is not True:
            advice.append('%s: annotations.readOnlyHint is not true; clients treat the tool as a write action' % tag)
    if bad:
        emit('F', label + ' tool definitions are well formed', '; '.join(bad))
    else:
        emit('P', label + ' tool definitions are well formed')
    for item in advice:
        emit('W', label + ' tool metadata', item)
    return 0


def cmd_call(body, hdr, era):
    label = '[%s] tools/call' % era
    try:
        msg = load(body, hdr)
    except Exception as exc:
        emit('F', label + ' returns a JSON-RPC result', str(exc))
        return 0
    res = msg.get('result') if isobj(msg) else None
    if not isobj(res):
        emit('F', label + ' returns a JSON-RPC result', 'got %s' % short(msg))
        return 0
    emit('P', label + ' returns a JSON-RPC result')
    content = res.get('content')
    bad = []
    chars = 0
    has_text = False
    if not islist(content):
        bad.append('content must be an array')
    else:
        for i, block in enumerate(content):
            if not isobj(block) or not isstr(block.get('type')):
                bad.append('content[%d] needs a string "type"' % i)
            elif block['type'] == 'text':
                if not isstr(block.get('text')):
                    bad.append('content[%d].text must be a string' % i)
                else:
                    has_text = True
                    chars += len(block['text'])
    if 'isError' in res and not isinstance(res['isError'], bool):
        bad.append('isError must be a boolean')
    if era == 'legacy' and 'structuredContent' in res and not isobj(res['structuredContent']):
        bad.append('structuredContent must be a JSON object in protocol versions up to 2025-11-25')
    if era == 'modern' and res.get('resultType') != 'complete':
        bad.append('resultType must be "complete"')
    if bad:
        emit('F', label + ' result has content[] and valid fields', '; '.join(bad))
    else:
        emit('P', label + ' result has content[] and valid fields')
    if chars > CLAUDE_RESULT_LIMIT:
        emit('F', label + ' text result fits in 150,000 characters', '%d characters' % chars)
    else:
        emit('P', label + ' text result fits in 150,000 characters')
    if res.get('isError') is True:
        emit('W', label + ' result', 'the tool reported isError:true for {} arguments')
    if 'structuredContent' in res and not has_text:
        emit('W', label + ' result', 'structuredContent without a text block; some clients read only content[]')
    return 0


COMMANDS = {
    'chk': cmd_chk, 'get': cmd_get, 'hdr': cmd_hdr, 'urlparts': cmd_urlparts,
    'tmpdir': cmd_tmpdir, 'rmtree': cmd_rmtree, 'gen': cmd_gen, 'jstr': cmd_jstr,
    'mcpname': cmd_mcpname, 'tools': cmd_tools, 'call': cmd_call,
}
sys.exit(COMMANDS[sys.argv[1]](*sys.argv[2:]))
PYEOF

py() { python3 -I -c "$PY" "$@"; }

# --------------------------------------------------------------------------
# Bookkeeping
# --------------------------------------------------------------------------
n_pass=0
n_fail=0
n_warn=0

pass() { printf 'PASS  %s\n' "$1"; n_pass=$((n_pass + 1)); }
fail() { printf 'FAIL  %s -- %s\n' "$1" "$2"; n_fail=$((n_fail + 1)); }
warn() { printf 'WARN  %s -- %s\n' "$1" "$2"; n_warn=$((n_warn + 1)); }
skip() { printf 'SKIP  %s -- %s\n' "$1" "$2"; }
note() { printf 'INFO  %s\n' "$1"; }

emit_lines() {
  local kind name detail
  while IFS=$'\t' read -r kind name detail; do
    case $kind in
      P) pass "$name" ;;
      F) fail "$name" "$detail" ;;
      W) warn "$name" "$detail" ;;
    esac
  done
}

ORIGIN=
ENDPOINT_PATH=
{ read -r ORIGIN; read -r ENDPOINT_PATH; } < <(py urlparts "$URL")
if [ -z "$ORIGIN" ]; then
  printf 'not an http(s) URL: %s\n' "$URL" >&2
  exit 2
fi

T=$(py tmpdir)
if [ -z "$T" ] || [ ! -d "$T" ]; then
  printf 'could not create a temporary directory\n' >&2
  exit 2
fi
cleanup() { py rmtree "$T"; }
trap cleanup EXIT

STATUS=000
CURL_RC=0
CURL_ERR=
HDR=
BODY=
SESSION_ARGS=()
HOST_ARGS=()
if [ -n "${MCP_PUBLIC_HOST:-}" ]; then
  HOST_ARGS=(-H "Host: $MCP_PUBLIC_HOST")
fi

# http <tag> <method> <url> [curl args...]
# Sets STATUS, CURL_RC, CURL_ERR, HDR (header file) and BODY (body file).
http() {
  local tag=$1 method=$2 url=$3
  shift 3
  HDR="$T/$tag.h"
  BODY="$T/$tag.b"
  : >"$HDR"
  : >"$BODY"
  STATUS=$(curl -sS -X "$method" --max-time "$TIMEOUT" -o "$BODY" -D "$HDR" \
    -w '%{http_code}' "$@" "$url" 2>"$T/$tag.err")
  CURL_RC=$?
  CURL_ERR=$(<"$T/$tag.err")
  [ -n "$STATUS" ] || STATUS=000
}

# post <tag> <body> [curl args...]: a JSON POST with the Accept header clients send.
post() {
  local tag=$1 data=$2
  shift 2
  http "$tag" POST "$URL" \
    -H 'Content-Type: application/json' \
    -H 'Accept: application/json, text/event-stream' \
    ${HOST_ARGS[@]+"${HOST_ARGS[@]}"} "$@" --data-binary "$data"
}

# lpost: legacy-era request after initialize (negotiated version + session, if any).
lpost() {
  local tag=$1 data=$2
  shift 2
  post "$tag" "$data" -H "MCP-Protocol-Version: $NEGOTIATED" \
    ${SESSION_ARGS[@]+"${SESSION_ARGS[@]}"} "$@"
}

# mpost <tag> <Mcp-Method value> <body> [curl args...]: modern-era request.
mpost() {
  local tag=$1 method=$2 data=$3
  shift 3
  post "$tag" "$data" -H "MCP-Protocol-Version: $MODERN_VERSION" -H "Mcp-Method: $method" "$@"
}

status_in() {
  local want
  for want in "$@"; do
    [ "$STATUS" = "$want" ] && return 0
  done
  return 1
}

# check_status <name> <allowed status>...
check_status() {
  local name=$1
  shift
  if status_in "$@"; then
    pass "$name"
  else
    fail "$name" "HTTP $STATUS, expected $*${CURL_ERR:+ ($CURL_ERR)}"
  fi
}

# expect <name> <python expression over d (message), r (result), e (error)>
expect() {
  local name=$1 expr=$2 out
  if out=$(py chk "$BODY" "$HDR" "$expr" 2>&1); then
    pass "$name"
  else
    fail "$name" "HTTP $STATUS; ${out:-check failed}"
  fi
}

# expect_error <name> <code> <allowed status>...: status plus JSON-RPC error code.
expect_error() {
  local name=$1 code=$2
  shift 2
  if ! status_in "$@"; then
    fail "$name" "HTTP $STATUS, expected $*${CURL_ERR:+ ($CURL_ERR)}"
    return
  fi
  expect "$name" "isobj(e) and e.get('code') == $code and isstr(e.get('message'))"
}

# expect_reject <name> <code>: HTTP 400; a body, if present, must carry <code>.
expect_reject() {
  local name=$1 code=$2
  if [ "$STATUS" != 400 ]; then
    fail "$name" "HTTP $STATUS, expected 400${CURL_ERR:+ ($CURL_ERR)}"
  elif [ ! -s "$BODY" ]; then
    pass "$name"
  else
    expect "$name" "isobj(e) and e.get('code') == $code and d.get('id') is None"
  fi
}

check_json_ctype() {
  local name=$1 ctype
  ctype=$(py hdr "$HDR" content-type)
  case $ctype in
    application/json*|text/event-stream*) pass "$name" ;;
    *) fail "$name" "Content-Type is '${ctype:-missing}'" ;;
  esac
}

META='"_meta":{"io.modelcontextprotocol/protocolVersion":"'$MODERN_VERSION'","io.modelcontextprotocol/clientInfo":{"name":"mcp-conformance","version":"1"},"io.modelcontextprotocol/clientCapabilities":{}}'
NEGOTIATED=$LEGACY_VERSION

# --------------------------------------------------------------------------
# 0. Reachability
# --------------------------------------------------------------------------
http reach GET "$URL" -H 'Accept: text/event-stream' ${HOST_ARGS[@]+"${HOST_ARGS[@]}"} --max-time 5
if [ "$STATUS" = 000 ] && [ "$CURL_RC" -ne 28 ]; then
  printf 'cannot reach %s: %s\n' "$URL" "${CURL_ERR:-curl exit $CURL_RC}" >&2
  exit 2
fi

# --------------------------------------------------------------------------
# 1. Auth discovery probes. An authless server has no OAuth metadata, so every
#    probe must be a clean 404, never a 200 page, a redirect or a 5xx.
# --------------------------------------------------------------------------
probe() {
  local name=$1 path=$2
  http probe GET "$ORIGIN$path" -H 'Accept: application/json' ${HOST_ARGS[@]+"${HOST_ARGS[@]}"}
  check_status "[auth] GET $path returns 404" 404
}
probe prm-root /.well-known/oauth-protected-resource
probe as-root /.well-known/oauth-authorization-server
probe oidc-root /.well-known/openid-configuration
if [ -n "$ENDPOINT_PATH" ]; then
  probe prm-path "/.well-known/oauth-protected-resource$ENDPOINT_PATH"
  probe as-path "/.well-known/oauth-authorization-server$ENDPOINT_PATH"
  probe oidc-path "/.well-known/openid-configuration$ENDPOINT_PATH"
  probe oidc-append "$ENDPOINT_PATH/.well-known/openid-configuration"
fi
http dcr POST "$ORIGIN/register" -H 'Content-Type: application/json' \
  ${HOST_ARGS[@]+"${HOST_ARGS[@]}"} --data-binary '{"client_name":"mcp-conformance","redirect_uris":["https://client.invalid/cb"]}'
check_status "[auth] POST /register (client registration fallback) returns 404 or 405" 404 405

# --------------------------------------------------------------------------
# 2. Modern era: protocol 2026-07-28, no handshake, per-request metadata.
# --------------------------------------------------------------------------
MODERN_TOOL=
if [ "$ERAS" = legacy ]; then
  skip "[modern] 2026-07-28 checks" "MCP_ERAS=legacy"
else
  mpost m-discover server/discover '{"jsonrpc":"2.0","id":"discover-1","method":"server/discover","params":{'"$META"'}}'
  check_status "[modern] server/discover returns 200" 200
  check_json_ctype "[modern] server/discover answers application/json (or SSE)"
  if [ -n "$(py hdr "$HDR" www-authenticate)" ] || [ "$STATUS" = 401 ]; then
    fail "[modern] server/discover asks for no credentials" "HTTP $STATUS with WWW-Authenticate '$(py hdr "$HDR" www-authenticate)'"
  else
    pass "[modern] server/discover asks for no credentials"
  fi
  expect "[modern] server/discover echoes the string id" \
    "d.get('jsonrpc') == '2.0' and d.get('id') == 'discover-1' and isobj(r) and e is None"
  expect "[modern] server/discover result has resultType complete" "r.get('resultType') == 'complete'"
  expect "[modern] server/discover lists $MODERN_VERSION in supportedVersions" \
    "islist(r.get('supportedVersions')) and '$MODERN_VERSION' in r['supportedVersions'] and all(isstr(v) and DATE.match(v) for v in r['supportedVersions'])"
  expect "[modern] server/discover declares the tools capability" \
    "isobj(r.get('capabilities')) and isobj(r['capabilities'].get('tools'))"
  expect "[modern] server/discover carries ttlMs and cacheScope" \
    "isint(r.get('ttlMs')) and r['ttlMs'] >= 0 and r.get('cacheScope') in ('public', 'private')"
  if py chk "$BODY" "$HDR" "isstr(r['_meta']['io.modelcontextprotocol/serverInfo']['name']) and isstr(r['_meta']['io.modelcontextprotocol/serverInfo']['version'])" >/dev/null 2>&1; then
    pass "[modern] server/discover identifies the server in _meta serverInfo"
  else
    warn "[modern] server/discover identifies the server in _meta serverInfo" "missing; the spec says SHOULD"
  fi

  mpost m-list tools/list '{"jsonrpc":"2.0","id":2,"method":"tools/list","params":{'"$META"'}}'
  check_status "[modern] tools/list returns 200" 200
  expect "[modern] tools/list echoes the numeric id and has resultType complete" \
    "d.get('id') == 2 and isint(d['id']) and r.get('resultType') == 'complete'"
  expect "[modern] tools/list carries ttlMs and cacheScope" \
    "isint(r.get('ttlMs')) and r['ttlMs'] >= 0 and r.get('cacheScope') in ('public', 'private')"
  emit_lines < <(py tools "$BODY" "$HDR" modern)
  MODERN_TOOL=$(py get "$BODY" "$HDR" "r['tools'][0]['name']" 2>/dev/null)

  if [ -z "$MODERN_TOOL" ]; then
    fail "[modern] tools/call of the first listed tool" "no tool name available from tools/list"
  else
    TOOL_JSON=$(py jstr "$MODERN_TOOL")
    TOOL_HDR=$(py mcpname "$MODERN_TOOL")
    CALL='{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":'"$TOOL_JSON"',"arguments":{},'"$META"'}}'

    mpost m-call tools/call "$CALL" -H "Mcp-Name: $TOOL_HDR"
    check_status "[modern] tools/call '$MODERN_TOOL' with {} returns 200" 200
    emit_lines < <(py call "$BODY" "$HDR" modern)

    mpost m-mismatch tools/call "$CALL" -H 'Mcp-Name: not-the-tool-in-the-body'
    expect_error "[modern] Mcp-Name header that differs from the body gets 400 and -32020" -32020 400

    post m-nomethod "$CALL" -H "MCP-Protocol-Version: $MODERN_VERSION" -H "Mcp-Name: $TOOL_HDR"
    expect_error "[modern] missing Mcp-Method header gets 400 and -32020" -32020 400
  fi

  post m-vermismatch '{"jsonrpc":"2.0","id":4,"method":"tools/list","params":{'"$META"'}}' \
    -H 'MCP-Protocol-Version: 2099-01-01' -H 'Mcp-Method: tools/list'
  if status_in 400 && py chk "$BODY" "$HDR" "isobj(e) and e.get('code') in (-32020, -32022)" >/dev/null 2>&1; then
    pass "[modern] MCP-Protocol-Version header that differs from _meta gets 400 and -32020"
  else
    fail "[modern] MCP-Protocol-Version header that differs from _meta gets 400 and -32020" "HTTP $STATUS"
  fi

  post m-badver '{"jsonrpc":"2.0","id":5,"method":"tools/list","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2099-01-01","io.modelcontextprotocol/clientCapabilities":{}}}}' \
    -H 'MCP-Protocol-Version: 2099-01-01' -H 'Mcp-Method: tools/list'
  expect_error "[modern] unsupported protocol version gets 400 and -32022" -32022 400
  expect "[modern] the -32022 error lists supported versions" \
    "islist(e['data']['supported']) and '$MODERN_VERSION' in e['data']['supported']"

  mpost m-unknown does/not_exist '{"jsonrpc":"2.0","id":6,"method":"does/not_exist","params":{'"$META"'}}'
  expect_error "[modern] unknown method gets 404 and -32601" -32601 404
  expect "[modern] unknown method error echoes the request id" "d.get('id') == 6"

  mpost m-nocaps tools/list '{"jsonrpc":"2.0","id":7,"method":"tools/list","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"'$MODERN_VERSION'"}}}'
  expect_error "[modern] request without clientCapabilities in _meta gets 400 and -32602" -32602 400

  mpost m-notool tools/call '{"jsonrpc":"2.0","id":8,"method":"tools/call","params":{"name":"no_such_tool_exists","arguments":{},'"$META"'}}' \
    -H 'Mcp-Name: no_such_tool_exists'
  expect_error "[modern] tools/call of an unknown tool is a -32602 protocol error" -32602 200 400 404
fi

# --------------------------------------------------------------------------
# 3. Legacy era: protocol 2025-11-25 and earlier, initialize handshake.
# --------------------------------------------------------------------------
if [ "$ERAS" = modern ]; then
  skip "[legacy] initialize-era checks" "MCP_ERAS=modern"
else
  post l-init '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"'$LEGACY_VERSION'","capabilities":{},"clientInfo":{"name":"mcp-conformance","version":"1"}}}'
  check_status "[legacy] initialize returns 200" 200
  check_json_ctype "[legacy] initialize answers application/json (or SSE)"
  if [ -n "$(py hdr "$HDR" www-authenticate)" ] || [ "$STATUS" = 401 ]; then
    fail "[legacy] initialize asks for no credentials" "HTTP $STATUS with WWW-Authenticate '$(py hdr "$HDR" www-authenticate)'"
  else
    pass "[legacy] initialize asks for no credentials"
  fi
  expect "[legacy] initialize echoes the numeric id in a JSON-RPC result" \
    "d.get('jsonrpc') == '2.0' and d.get('id') == 1 and isint(d['id']) and isobj(r) and e is None"
  expect "[legacy] initialize agrees on protocolVersion $LEGACY_VERSION" "r.get('protocolVersion') == '$LEGACY_VERSION'"
  expect "[legacy] initialize declares the tools capability" \
    "isobj(r.get('capabilities')) and isobj(r['capabilities'].get('tools'))"
  expect "[legacy] initialize returns serverInfo.name and serverInfo.version" \
    "isstr(r['serverInfo']['name']) and r['serverInfo']['name'] != '' and isstr(r['serverInfo']['version'])"
  expect "[legacy] initialize instructions, if present, is a string" "'instructions' not in r or isstr(r['instructions'])"
  NEGOTIATED=$(py get "$BODY" "$HDR" "r['protocolVersion']" 2>/dev/null)
  [ -n "$NEGOTIATED" ] || NEGOTIATED=$LEGACY_VERSION

  SESSION=$(py hdr "$HDR" mcp-session-id)
  if [ -n "$SESSION" ]; then
    SESSION_ARGS=(-H "Mcp-Session-Id: $SESSION")
    note "server issued Mcp-Session-Id; later legacy requests send it back (a stateless server may omit it)"
  else
    note "server issued no Mcp-Session-Id (stateless)"
  fi

  post l-init-old '{"jsonrpc":"2.0","id":11,"method":"initialize","params":{"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"mcp-conformance","version":"1"}}}'
  expect "[legacy] initialize asking for 2025-06-18 returns a result with a dated protocolVersion" \
    "isobj(r) and isstr(r.get('protocolVersion')) and DATE.match(r['protocolVersion']) is not None"

  post l-init-future '{"jsonrpc":"2.0","id":12,"method":"initialize","params":{"protocolVersion":"2099-01-01","capabilities":{},"clientInfo":{"name":"mcp-conformance","version":"1"}}}'
  expect "[legacy] initialize asking for an unknown version answers with a supported one, not an error" \
    "isobj(r) and isstr(r.get('protocolVersion')) and DATE.match(r['protocolVersion']) is not None and r['protocolVersion'] != '2099-01-01'"

  lpost l-inited '{"jsonrpc":"2.0","method":"notifications/initialized"}'
  check_status "[legacy] notifications/initialized returns 202" 202
  if [ -s "$BODY" ]; then
    fail "[legacy] notifications/initialized has an empty body" "body is not empty"
  else
    pass "[legacy] notifications/initialized has an empty body"
  fi

  lpost l-ping '{"jsonrpc":"2.0","id":"ping-1","method":"ping"}'
  check_status "[legacy] ping returns 200" 200
  expect "[legacy] ping echoes the string id with an empty result" "d.get('id') == 'ping-1' and r == {} and e is None"

  lpost l-list '{"jsonrpc":"2.0","id":2,"method":"tools/list","params":{}}'
  check_status "[legacy] tools/list returns 200" 200
  check_json_ctype "[legacy] tools/list answers application/json (or SSE)"
  expect "[legacy] tools/list echoes the id in a JSON-RPC result" "d.get('id') == 2 and isobj(r) and e is None"
  emit_lines < <(py tools "$BODY" "$HDR" legacy)
  LEGACY_TOOL=$(py get "$BODY" "$HDR" "r['tools'][0]['name']" 2>/dev/null)

  if [ -z "$LEGACY_TOOL" ]; then
    fail "[legacy] tools/call of the first listed tool" "no tool name available from tools/list"
  else
    lpost l-call '{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":'"$(py jstr "$LEGACY_TOOL")"',"arguments":{}}}'
    check_status "[legacy] tools/call '$LEGACY_TOOL' with {} returns 200" 200
    expect "[legacy] tools/call echoes the id" "d.get('id') == 3"
    emit_lines < <(py call "$BODY" "$HDR" legacy)
  fi

  lpost l-notool '{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"no_such_tool_exists","arguments":{}}}'
  expect_error "[legacy] tools/call of an unknown tool is a -32602 protocol error" -32602 200 400 404

  lpost l-unknown '{"jsonrpc":"2.0","id":5,"method":"does/not_exist","params":{}}'
  expect_error "[legacy] unknown method gets JSON-RPC error -32601" -32601 200 400 404
  expect "[legacy] unknown method error echoes the request id" "d.get('id') == 5"

  post l-badhdr '{"jsonrpc":"2.0","id":6,"method":"tools/list","params":{}}' \
    -H 'MCP-Protocol-Version: 1999-01-01' ${SESSION_ARGS[@]+"${SESSION_ARGS[@]}"}
  check_status "[legacy] unsupported MCP-Protocol-Version header gets 400" 400

  post l-nohdr '{"jsonrpc":"2.0","id":7,"method":"tools/list","params":{}}' ${SESSION_ARGS[@]+"${SESSION_ARGS[@]}"}
  check_status "[legacy] request without MCP-Protocol-Version header is still served (200)" 200
fi

# --------------------------------------------------------------------------
# 4. Transport and robustness. These use whichever era is enabled.
# --------------------------------------------------------------------------
# list_any <tag> [curl args...]: a valid tools/list in an enabled era.
list_any() {
  local tag=$1
  shift
  if [ "$ERAS" = modern ]; then
    mpost "$tag" tools/list '{"jsonrpc":"2.0","id":50,"method":"tools/list","params":{'"$META"'}}' "$@"
  else
    lpost "$tag" '{"jsonrpc":"2.0","id":50,"method":"tools/list","params":{}}' "$@"
  fi
}
era_headers=()
if [ "$ERAS" = modern ]; then
  era_headers=(-H "MCP-Protocol-Version: $MODERN_VERSION" -H 'Mcp-Method: tools/list')
else
  era_headers=(-H "MCP-Protocol-Version: $NEGOTIATED" ${SESSION_ARGS[@]+"${SESSION_ARGS[@]}"})
fi

http t-get GET "$URL" -H 'Accept: text/event-stream' ${HOST_ARGS[@]+"${HOST_ARGS[@]}"} --max-time 5
GET_CTYPE=$(py hdr "$HDR" content-type)
if [ "$STATUS" = 405 ]; then
  pass "[http] GET on the endpoint returns 405"
  case $(py hdr "$HDR" allow) in
    *POST*) pass "[http] the 405 response carries an Allow header naming POST" ;;
    *) fail "[http] the 405 response carries an Allow header naming POST" "Allow is '$(py hdr "$HDR" allow)'" ;;
  esac
else
  case $GET_CTYPE in
    text/event-stream*)
      warn "[http] GET on the endpoint returns 405" "server opened an SSE stream; legal up to 2025-11-25, removed in 2026-07-28" ;;
    *)
      fail "[http] GET on the endpoint returns 405" "HTTP $STATUS with Content-Type '${GET_CTYPE:-missing}'" ;;
  esac
fi

http t-delete DELETE "$URL" ${HOST_ARGS[@]+"${HOST_ARGS[@]}"}
if [ ${#SESSION_ARGS[@]} -gt 0 ]; then
  check_status "[http] DELETE without a session id returns 400, 404 or 405" 400 404 405
else
  check_status "[http] DELETE on the endpoint returns 405" 405
fi

post t-malformed '{"jsonrpc":"2.0","id":1,"method":"tools/list",' "${era_headers[@]}"
expect_reject "[http] malformed JSON gets 400 (and -32700 if a body is sent)" -32700

post t-notrpc '{"hello":"world"}' "${era_headers[@]}"
expect_reject "[http] JSON that is not a JSON-RPC message gets 400 (and -32600 if a body is sent)" -32600

post t-batch '[{"jsonrpc":"2.0","id":1,"method":"tools/list","params":{}},{"jsonrpc":"2.0","id":2,"method":"tools/list","params":{}}]' "${era_headers[@]}"
expect_reject "[http] JSON-RPC batch (array) gets 400 (and -32600 if a body is sent)" -32600

post t-empty '' "${era_headers[@]}"
check_status "[http] POST with an empty body gets 400" 400

if [ "$ERAS" = modern ]; then
  skip "[http] unknown notification returns 202" "2026-07-28 defines no client notifications over HTTP"
else
  lpost t-notif '{"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":12345,"reason":"conformance"}}'
  check_status "[http] a notification the server does not act on still returns 202" 202
fi

if [ "${MCP_ALLOW_ANY_ORIGIN:-0}" = 1 ]; then
  skip "[http] request with a foreign Origin header gets 403" "MCP_ALLOW_ANY_ORIGIN=1"
else
  list_any t-origin -H 'Origin: https://attacker.invalid'
  check_status "[http] request with a foreign Origin header gets 403" 403
fi

list_any t-noorigin
check_status "[http] request without an Origin header is served (200)" 200

if [ -n "${MCP_PUBLIC_HOST:-}" ]; then
  pass "[http] requests with Host: $MCP_PUBLIC_HOST were used for every check above"
fi

if [ "${MCP_SKIP_CHUNKED:-0}" = 1 ]; then
  skip "[http] chunked request body is accepted" "MCP_SKIP_CHUNKED=1"
else
  list_any t-chunked -H 'Transfer-Encoding: chunked'
  if [ "$STATUS" = 200 ]; then
    expect "[http] chunked request body is accepted" "isobj(r) and islist(r.get('tools'))"
  else
    fail "[http] chunked request body is accepted" "HTTP $STATUS${CURL_ERR:+ ($CURL_ERR)}; a tunnel may send Transfer-Encoding: chunked"
  fi
fi

py gen "$OVERSIZE" "$T/oversize.json"
post t-big "@$T/oversize.json" -H 'Expect:' "${era_headers[@]}"
if status_in 413; then
  pass "[http] oversized body ($OVERSIZE bytes) gets 413"
elif status_in 400; then
  pass "[http] oversized body ($OVERSIZE bytes) gets 413 (server answered 400, also a refusal)"
elif [ "$STATUS" = 000 ]; then
  fail "[http] oversized body ($OVERSIZE bytes) gets 413" "no HTTP response (${CURL_ERR:-curl exit $CURL_RC}); send 413 and drain or half-close before closing"
else
  fail "[http] oversized body ($OVERSIZE bytes) gets 413" "HTTP $STATUS; the server must cap request size (see MCP_OVERSIZE_BYTES)"
fi

list_any t-alive
if [ "$STATUS" = 200 ]; then
  expect "[http] server still answers tools/list after the abuse cases" "isobj(r) and islist(r.get('tools'))"
else
  fail "[http] server still answers tools/list after the abuse cases" "HTTP $STATUS${CURL_ERR:+ ($CURL_ERR)}"
fi

# --------------------------------------------------------------------------
printf '\n%d passed, %d failed, %d warnings\n' "$n_pass" "$n_fail" "$n_warn"
[ "$n_fail" -eq 0 ] || exit 1
exit 0
