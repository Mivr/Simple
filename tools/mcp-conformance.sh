#!/usr/bin/env bash
# mcp-conformance.sh - black-box checks of the club MCP server `clubd` over HTTP on
# loopback: the transport and protocol rules every tools-only MCP server answers (the two
# protocol eras, headers, origins), then the club's own contract (15 family tools over 15
# toolsets, each taking an action that names one of 99 operations, annotations, the caller
# read from Cf-Access-Jwt-Assertion, the feedback, people, money, staff, reservation, POS,
# sync, cash ledger, notification, bank and invoice tools, start-up refusals, replay after a
# restart, the import into the running service).
#
# Usage:
#   mcp-conformance.sh <base-url>        e.g. http://127.0.0.1:8080/mcp
#
# It plays the conversation a chat client would: auth-discovery probes, the
# 2026-07-28 stateless flow (server/discover, tools/list, tools/call), the
# 2025-11-25 handshake flow (initialize, notifications/initialized, ping,
# tools/list, tools/call), then error and transport cases, then the club checks.
# It prints one PASS/FAIL/SKIP line per check and exits non-zero if any check failed.
# WARN lines are advice and do not change the exit code.
#
# Needs only bash, curl, python3 (standard library) and coreutils (base64, timeout, stat).
# The rules behind each wave 1 check, with source links, are in docs/mcp-clients.md; the
# club rules are in systems/club/root/{clubd,app}/README.md, plan/wave2.md sections 8 and 11
# and the README of each tool module.
#
# Two ways to run it:
#
#   managed   CLUBD_BIN=/path/to/clubd mcp-conformance.sh http://127.0.0.1:PORT/mcp
#             The script starts its own `clubd serve` on that port (loopback only; the port must
#             be free) with a fresh data directory, a credentials file with ACCESS_MODE=log and an
#             invented issuer and audience, and runs every check, including the ones that need the
#             process: start-up refusals by exit code and message, the enforce mode on a second
#             instance, replay after a restart and after SIGKILL, `clubd import`, and that an idle
#             server writes nothing. The server and its data are removed at the end.
#   external  mcp-conformance.sh http://127.0.0.1:PORT/mcp
#             Against a server that is already running. It must run with ACCESS_MODE=log (the
#             checks send unsigned test tokens). The checks that need the binary or the data
#             directory print SKIP. The checks write feedback, people, positions and a forecast
#             under names made from the run number, so they can be repeated.
#
# Environment:
#   CLUBD_BIN=path                managed mode (above); the built clubd binary
#   CLUBD_ISSUER=https://team.example.com   issuer written to the credentials file and the tokens
#   CLUBD_AUDIENCE=club-conformance         audience, likewise
#   MCP_ERAS=both|legacy|modern   which protocol eras the server claims (default both)
#   MCP_TIMEOUT=15                per-request timeout in seconds
#   MCP_OVERSIZE_BYTES=8388608    size of the oversized request body
#   MCP_ALLOW_ANY_ORIGIN=1        skip the "foreign Origin gets 403" check
#   MCP_SKIP_CHUNKED=1            skip the chunked request body check
#   MCP_PUBLIC_HOST=name          also send "Host: name", as a tunnel would
#
# The tokens are built here with base64 and printf: a JSON header, a payload with the email,
# issuer, audience and times, and a made-up signature. No key exists anywhere; in log mode the
# server reads the email without checking the signature, in enforce mode it refuses them.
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


def tool_text(res):
    if not isinstance(res, dict) or not isinstance(res.get('content'), list):
        return ''
    return ''.join(b.get('text', '') for b in res['content']
                   if isinstance(b, dict) and b.get('type') == 'text' and isinstance(b.get('text'), str))


def scope(msg):
    is_obj = isinstance(msg, dict)
    res = msg.get('result') if is_obj else None
    return {
        'd': msg,
        'r': res,
        'e': msg.get('error') if is_obj else None,
        't': tool_text(res),
        'x': isinstance(res, dict) and res.get('isError') is True,
        'isint': isint, 'isstr': isstr, 'isobj': isobj, 'islist': islist,
        'DATE': DATE, 'NAME': NAME, 're': re, 'json': json, 'FAMILIES': FAMILIES,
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


FAMILIES = ['calendar', 'people', 'sync', 'feedback', 'money', 'pos', 'reservations', 'shifts', 'cash',
            'notifications', 'bank', 'invoices', 'books', 'monthend', 'labour']
TOOLSETS = 15
ACTIONS = [
    ('list_upcoming_events', 'calendar', 'upcoming'), ('find_events', 'calendar', 'find'),
    ('list_series', 'calendar', 'series'),
    ('list_people', 'people', 'list'), ('add_person', 'people', 'add'), ('update_person', 'people', 'update'),
    ('remove_person', 'people', 'remove'),
    ('get_sync_status', 'sync', 'status'), ('sync_now', 'sync', 'run'),
    ('request_feature', 'feedback', 'request'), ('report_bug', 'feedback', 'report'),
    ('list_requests', 'feedback', 'list'), ('get_request', 'feedback', 'get'),
    ('comment_on_request', 'feedback', 'comment'), ('edit_request', 'feedback', 'edit'),
    ('withdraw_request', 'feedback', 'withdraw'), ('set_request_status', 'feedback', 'set_status'),
    ('get_night_income', 'money', 'get'), ('list_income', 'money', 'list'),
    ('set_night_forecast', 'money', 'set_forecast'),
    ('list_products', 'pos', 'list_products'), ('list_categories', 'pos', 'list_categories'),
    ('add_product', 'pos', 'add_product'), ('update_product', 'pos', 'update_product'),
    ('remove_product', 'pos', 'remove_product'), ('restore_product', 'pos', 'restore_product'),
    ('get_product_change', 'pos', 'check_changes'), ('add_category', 'pos', 'add_category'),
    ('update_category', 'pos', 'update_category'), ('remove_category', 'pos', 'remove_category'),
    ('list_reservations', 'reservations', 'list'), ('get_reservation', 'reservations', 'get'),
    ('update_reservation', 'reservations', 'update'), ('cancel_reservation', 'reservations', 'cancel'),
    ('reinstate_reservation', 'reservations', 'reinstate'), ('book_reservation', 'reservations', 'book'),
    ('list_shifts', 'shifts', 'list'), ('my_shifts', 'shifts', 'mine'), ('assign_shift', 'shifts', 'assign'),
    ('unassign_shift', 'shifts', 'unassign'), ('add_shift', 'shifts', 'add'), ('remove_shift', 'shifts', 'remove'),
    ('list_default_shifts', 'shifts', 'list_defaults'), ('set_default_shifts', 'shifts', 'set_defaults'),
    ('list_positions', 'shifts', 'list_positions'), ('set_position', 'shifts', 'set_position'),
    ('list_cash_ledger', 'cash', 'list'), ('get_cash_balance', 'cash', 'balance'),
    ('get_cash_summary', 'cash', 'summary'), ('list_cash_counts', 'cash', 'counts'),
    ('add_cash_entry', 'cash', 'add'), ('void_cash_entry', 'cash', 'void'), ('record_cash_count', 'cash', 'count'),
    ('book_till_cash', 'cash', 'book_till'),
    ('list_notifications', 'notifications', 'list'), ('mark_notification_done', 'notifications', 'mark_done'),
    ('get_card_income', 'bank', 'card_income'), ('get_wallet', 'bank', 'wallet'),
    ('request_payment', 'bank', 'request_payment'), ('list_payment_requests', 'bank', 'list_requests'),
    ('mark_payment_paid', 'bank', 'mark_paid'), ('cancel_payment_request', 'bank', 'cancel_request'),
    ('submit_invoice_file', 'invoices', 'submit_file'), ('list_invoice_files_to_read', 'invoices', 'list_files'),
    ('submit_invoice_reading', 'invoices', 'submit_reading'), ('list_invoices', 'invoices', 'list'),
    ('get_invoice', 'invoices', 'get'), ('correct_invoice', 'invoices', 'correct'),
    ('link_invoice_payment', 'invoices', 'link_payment'), ('unlink_invoice_payment', 'invoices', 'unlink_payment'),
    ('mark_not_an_invoice', 'invoices', 'mark_not_invoice'),
    ('list_bank_accounts', 'books', 'accounts'), ('set_bank_account', 'books', 'set_account'),
    ('submit_bank_statement', 'books', 'submit_statement'), ('submit_bank_lines', 'books', 'submit_lines'),
    ('list_bank_lines', 'books', 'lines'), ('suggest_matches', 'books', 'suggest'),
    ('apply_certain_matches', 'books', 'apply_suggestions'), ('match_money', 'books', 'match'),
    ('dissolve_match', 'books', 'unmatch'), ('void_bank_entry', 'books', 'void'),
    ('get_month_status', 'monthend', 'status'), ('confirm_month_item', 'monthend', 'confirm'),
    ('list_fiscal_devices', 'monthend', 'devices'), ('set_fiscal_device', 'monthend', 'set_device'),
    ('submit_fiscal_report', 'monthend', 'submit_fiscal_report'), ('get_fiscal_month', 'monthend', 'fiscal'),
    ('set_supplier_class', 'monthend', 'set_supplier_class'), ('get_month_pnl', 'monthend', 'pnl'),
    ('export_month', 'monthend', 'export'), ('close_month', 'monthend', 'close'),
    ('reopen_month', 'monthend', 'reopen'),
    ('list_contracts', 'labour', 'contracts'), ('set_contract', 'labour', 'set_contract'),
    ('set_role', 'labour', 'set_role'), ('get_labour_report', 'labour', 'report'),
    ('get_staff_coverage', 'labour', 'coverage'), ('approve_schedule', 'labour', 'approve_schedule'),
    ('export_schedule', 'labour', 'export'),
]
READ_ONLY = {'calendar'}
IDEMPOTENT = {'sync', 'money', 'notifications'}
DESTRUCTIVE = {'people', 'feedback', 'pos', 'reservations', 'shifts', 'cash', 'notifications', 'bank', 'invoices',
               'books', 'monthend'}
DESCRIPTION_LIMIT = 2048
SCHEMA_KEYS = {
    'type', 'properties', 'required', 'additionalProperties', 'description', 'enum', 'minimum',
    'maximum', 'default', 'items', 'maxItems', 'minItems', 'minLength', 'maxLength', 'title',
    'pattern', 'format', 'uniqueItems',
}
SCHEMA_TYPES = {'object', 'array', 'string', 'integer', 'number', 'boolean', 'null'}
OLD_ARGUMENT_NAMES = {'from', 'to', 'start', 'end', 'series', 'page', 'comment_page', 'start_offset', 'end_offset'}
IMMEDIACY = re.compile(r'(?i)immediate|wait|not yet|outside system')
SNAKE = re.compile(r'^[a-z]+(_[a-z]+)*$')


def is_number(value):
    return isinstance(value, (int, float)) and not isinstance(value, bool)


def schema_problems(schema, where, top):
    bad = []
    if not isobj(schema):
        return ['%s: not an object' % where]
    for key in schema:
        if key not in SCHEMA_KEYS:
            bad.append('%s: unknown keyword %s' % (where, key))
    kinds = schema.get('type')
    kinds = kinds if islist(kinds) else [kinds]
    if kinds == [None] and 'enum' not in schema:
        bad.append('%s: no type' % where)
    for kind in kinds:
        if kind is not None and kind not in SCHEMA_TYPES:
            bad.append('%s: type %s is not a JSON Schema type' % (where, json.dumps(kind)))
    if 'enum' in schema and (not islist(schema['enum']) or not schema['enum']):
        bad.append('%s: enum must be a non-empty array' % where)
    low, high = schema.get('minimum'), schema.get('maximum')
    for name in ('minimum', 'maximum'):
        if name in schema and not is_number(schema[name]):
            bad.append('%s: %s is not a number' % (where, name))
    if is_number(low) and is_number(high) and low > high:
        bad.append('%s: minimum is above maximum' % where)
    default = schema.get('default')
    if is_number(default) and ((is_number(low) and default < low) or (is_number(high) and default > high)):
        bad.append('%s: default %s is outside minimum..maximum' % (where, default))
    if 'object' in kinds and 'properties' not in schema and isobj(schema.get('additionalProperties')):
        bad.extend(schema_problems(schema['additionalProperties'], where + '{}', False))
    elif 'object' in kinds:
        props = schema.get('properties')
        if not isobj(props):
            bad.append('%s: an object schema needs properties' % where)
            props = {}
        required = schema.get('required', [])
        if not islist(required) or not all(isstr(r) and r in props for r in required):
            bad.append('%s: required must list names that are properties' % where)
        if top and schema.get('additionalProperties') is not False:
            bad.append('%s: additionalProperties must be false (the tools refuse unknown arguments)' % where)
        for name, sub in props.items():
            bad.extend(schema_problems(sub, '%s.%s' % (where, name), False))
    if 'array' in kinds:
        if not isobj(schema.get('items')):
            bad.append('%s: an array schema needs items' % where)
        else:
            bad.extend(schema_problems(schema['items'], where + '[]', False))
    if 'description' in schema and not isstr(schema['description']):
        bad.append('%s: description is not a string' % where)
    return bad


def verdict(label, ok, detail=''):
    emit('P' if ok else 'F', label, detail)


def cmd_catalog(body, hdr, label):
    try:
        tools = load(body, hdr)['result']['tools']
    except Exception as exc:
        emit('F', label + ' tools/list answers', str(exc))
        return 0
    names = [t.get('name') for t in tools if isobj(t)]
    verdict(label + ' lists %d family tools' % len(FAMILIES), len(tools) == len(FAMILIES), 'got %d' % len(tools))
    if names == FAMILIES:
        verdict(label + ' lists the families in the registry order (%d toolsets)' % TOOLSETS, True)
    else:
        missing = [n for n in FAMILIES if n not in names]
        extra = [n for n in names if n not in FAMILIES]
        detail = ('missing %s; unexpected %s' % (missing, extra)) if missing or extra else 'same names in another order: %s' % names
        verdict(label + ' lists the families in the registry order (%d toolsets)' % TOOLSETS, False, detail)
    by_name = {t['name']: t for t in tools if isobj(t) and isstr(t.get('name'))}
    bad = [n for n in by_name if not SNAKE.match(n)]
    verdict(label + ' tool names are lower snake case', not bad, ', '.join(bad))
    bad = [n for n, t in by_name.items() if not isstr(t.get('title')) or not t['title'].strip()]
    verdict(label + ' every tool has a title', not bad, ', '.join(bad))
    bad = [n for n, t in by_name.items() if not isstr(t.get('description')) or len(t['description'].strip()) < 40]
    verdict(label + ' every tool has a description of 40 or more characters', not bad, ', '.join(bad))
    bad = [n for n, t in by_name.items() if isstr(t.get('description')) and len(t['description']) > DESCRIPTION_LIMIT]
    verdict(label + ' every description fits in %d characters (Claude Code cuts longer ones)' % DESCRIPTION_LIMIT, not bad, ', '.join(bad))
    family_checks(by_name, label)
    bad = []
    for n, t in by_name.items():
        bad.extend(schema_problems(t.get('inputSchema'), n, True))
    verdict(label + ' every inputSchema is a valid JSON Schema object', not bad, '; '.join(bad[:6]))
    bad = []
    for n, t in by_name.items():
        props = t['inputSchema'].get('properties', {}) if isobj(t.get('inputSchema')) else {}
        bad.extend('%s.%s' % (n, k) for k in props if k in OLD_ARGUMENT_NAMES)
    verdict(label + ' argument names follow ruling 22 (from_date, start_time, series_id, offset)', not bad, ', '.join(bad))
    bad = []
    for n, t in by_name.items():
        ann = t.get('annotations')
        if not isobj(ann):
            bad.append('%s has no annotations' % n)
            continue
        for hint in ('readOnlyHint', 'destructiveHint', 'idempotentHint', 'openWorldHint'):
            if hint in ann and not isinstance(ann[hint], bool):
                bad.append('%s.%s is not a boolean' % (n, hint))
    verdict(label + ' every tool carries annotations with boolean hints', not bad, '; '.join(bad[:6]))

    def hint(name, key):
        ann = by_name.get(name, {}).get('annotations')
        return ann.get(key) if isobj(ann) else None

    bad = [n for n in IDEMPOTENT if hint(n, 'idempotentHint') is not True or (hint(n, 'destructiveHint') is True) != (n in DESTRUCTIVE)]
    verdict(label + ' the %d idempotent families carry idempotentHint true, destructiveHint only when destructive' % len(IDEMPOTENT), not bad, ', '.join(sorted(bad)))
    bad = [n for n in by_name if n not in IDEMPOTENT and n not in READ_ONLY and hint(n, 'idempotentHint') is True]
    verdict(label + ' no other write family is marked idempotent', not bad, ', '.join(sorted(bad)))
    bad = [n for n in READ_ONLY if hint(n, 'readOnlyHint') is not True]
    verdict(label + ' the %d read-only tools carry readOnlyHint true' % len(READ_ONLY), not bad, ', '.join(sorted(bad)))
    bad = [n for n in READ_ONLY if hint(n, 'destructiveHint') is True]
    verdict(label + ' no read-only tool is marked destructive', not bad, ', '.join(sorted(bad)))
    writes = [n for n in by_name if n not in READ_ONLY]
    bad = [n for n in writes if hint(n, 'readOnlyHint') is True]
    verdict(label + ' none of the %d write tools carries readOnlyHint true' % len(writes), not bad, ', '.join(sorted(bad)))
    bad = [n for n in DESTRUCTIVE if hint(n, 'destructiveHint') is not True]
    verdict(label + ' the %d families with a removing or cancelling action carry destructiveHint true' % len(DESTRUCTIVE), not bad, ', '.join(sorted(bad)))
    bad = [n for n in writes if n not in DESTRUCTIVE and hint(n, 'destructiveHint') is True]
    verdict(label + ' no other write tool is marked destructive', not bad, ', '.join(sorted(bad)))
    bad = [n for n in writes if not IMMEDIACY.search(by_name[n].get('description', ''))]
    verdict(label + ' every write tool says whether its change is immediate or waits', not bad, ', '.join(sorted(bad)))
    return 0


def family_checks(by_name, label):
    bad = []
    for family in FAMILIES:
        tool = by_name.get(family, {})
        schema = tool.get('inputSchema') if isobj(tool.get('inputSchema')) else {}
        action = schema.get('properties', {}).get('action', {}) if isobj(schema.get('properties')) else {}
        want = [a for _, f, a in ACTIONS if f == family]
        if action.get('enum') != want:
            bad.append('%s actions %s' % (family, action.get('enum')))
        if schema.get('required') != ['action']:
            bad.append('%s required %s' % (family, schema.get('required')))
        text = tool.get('description', '') if isstr(tool.get('description')) else ''
        lines = [line for line in text.split('\n') if line.startswith('- ')]
        expected = ['- %s (%s): ' % (a, old) for old, f, a in ACTIONS if f == family]
        if len(lines) != len(expected) or any(not line.startswith(e) for line, e in zip(lines, expected)):
            bad.append('%s description lines' % family)
    verdict(label + ' each family lists its actions in its action enum and one description line each, old tool name in parentheses', not bad, '; '.join(bad[:6]))


def cmd_actions():
    for old, family, action in ACTIONS:
        print(old, family, action)
    return 0


def cmd_required(body, hdr):
    try:
        tools = load(body, hdr)['result']['tools']
    except Exception:
        return 1
    for t in tools:
        for line in t.get('description', '').split('\n'):
            match = re.match(r'- [a-z_]+ \(([a-z_]+)\): .*\(required\)', line)
            if match:
                print(match.group(1))
    return 0


def cmd_sametools(body_a, hdr_a, body_b, hdr_b):
    a = load(body_a, hdr_a)['result']['tools']
    b = load(body_b, hdr_b)['result']['tools']
    print('same' if a == b else 'different')
    return 0


def cmd_freeport():
    import socket
    sock = socket.socket()
    sock.bind(('127.0.0.1', 0))
    print(sock.getsockname()[1])
    sock.close()
    return 0


def cmd_mkimport(path, brand_name, event_name, series_name):
    import struct, time

    def rec(kind, payload):
        return struct.pack('<HBBIQQ', kind, 1, 0, 0, 0, 0) + payload + b'\0' * (72 - len(payload))

    def text(value, size):
        return value.encode('utf-8').ljust(size, b'\0')

    def uid(n):
        return n.to_bytes(16, 'big')

    start = (int(time.time()) // 86400 + 30) * 86400 + 20 * 3600
    event, series = uid(0xc0f0e001), uid(0xc0f05e51)
    out = rec(0x0103, struct.pack('<B3x', 1) + text(brand_name, 28) + text('https://club.example.com/e/', 40))
    out += rec(0x0106, series + text(series_name, 56))
    out += rec(0x0100, event + struct.pack('<qqBBBBB3x', start, start + 8 * 3600, 1, 0, 1, 1, 0))
    out += rec(0x0101, event + text(event_name, 56))
    out += rec(0x0102, event + text('conformance-night', 56))
    out += rec(0x0105, event + series)
    with open(path, 'wb') as fh:
        fh.write(out)
    print(time.strftime('%Y-%m-%d', time.gmtime(start)))
    return 0


def cmd_mkbadimport(path, kind):
    import struct
    if kind == 'short':
        data = b'\0' * 50
    else:
        data = struct.pack('<HBBIQQ', 0x0110, 1, 0, 0, 0, 0) + b'\0' * 72
    with open(path, 'wb') as fh:
        fh.write(data)
    return 0


def local_now(offset_s=7200):
    import calendar, time
    now = int(time.time())

    def last_sunday(year, month):
        last = calendar.monthrange(year, month)[1]
        day = max(d for d in range(last - 6, last + 1) if calendar.weekday(year, month, d) == 6)
        return calendar.timegm((year, month, day, 1, 0, 0))

    year = time.gmtime(now).tm_year
    summer = last_sunday(year, 3) <= now < last_sunday(year, 10)
    return now + offset_s + (3600 if summer else 0)


def cmd_localgap(text):
    import calendar, time
    m = re.search(r'(\d{4}-\d{2}-\d{2}) (\d{2}):(\d{2})', text)
    if not m:
        print('none')
        return 0
    shown = calendar.timegm(time.strptime('%s %s:%s' % m.groups(), '%Y-%m-%d %H:%M'))
    print(abs(shown - local_now()))
    return 0


def cmd_futuredate(salt, base_year):
    import datetime
    day = datetime.date(int(base_year), 1, 1) + datetime.timedelta(days=int(salt) % 3000)
    print(day.isoformat())
    return 0


def cmd_localday(days):
    import datetime
    day = datetime.datetime.utcfromtimestamp(local_now()).date() + datetime.timedelta(days=int(days))
    print(day.isoformat())
    return 0


def cmd_iban(salt):
    bban = 'XMPL' + ('%014d' % (int(salt) % 10 ** 14))
    digits = ''.join(str(int(c, 36)) for c in bban + 'BG00')
    print('BG%02d%s' % (98 - int(digits) % 97, bban))
    return 0


def cmd_md5(text):
    import hashlib
    print(hashlib.md5(text.encode('utf-8')).hexdigest())
    return 0


def cmd_desclen(body, hdr):
    for tool in load(body, hdr)['result']['tools']:
        print('%s %d' % (tool.get('name'), len(tool.get('description', ''))))
    return 0


def cmd_stable(path):
    out = []
    for line in open(path, encoding='utf-8', errors='replace').read().splitlines():
        out.append(re.sub(r'"now_utc":"[^"]*"', '"now_utc":"-"', line))
    print('\n'.join(out))
    return 0


def cmd_note(body, hdr, path):
    try:
        text = tool_text(load(body, hdr).get('result'))
    except Exception:
        print(0)
        return 0
    with open(path, 'a', encoding='utf-8') as fh:
        fh.write(text + '\n')
    print(len(text.encode('utf-8')))
    return 0


COMMANDS = {
    'chk': cmd_chk, 'get': cmd_get, 'hdr': cmd_hdr, 'urlparts': cmd_urlparts,
    'tmpdir': cmd_tmpdir, 'rmtree': cmd_rmtree, 'gen': cmd_gen, 'jstr': cmd_jstr,
    'mcpname': cmd_mcpname, 'tools': cmd_tools, 'call': cmd_call,
    'catalog': cmd_catalog, 'required': cmd_required, 'actions': cmd_actions, 'sametools': cmd_sametools,
    'freeport': cmd_freeport, 'mkimport': cmd_mkimport, 'mkbadimport': cmd_mkbadimport,
    'note': cmd_note, 'localgap': cmd_localgap, 'futuredate': cmd_futuredate, 'stable': cmd_stable,
    'localday': cmd_localday, 'iban': cmd_iban, 'md5': cmd_md5, 'desclen': cmd_desclen,
}
sys.exit(COMMANDS[sys.argv[1]](*sys.argv[2:]))
PYEOF

py() { python3 -I -c "$PY" "$@"; }

declare -A FAMILY_OF ACTION_OF
while read -r old_tool family action; do
  FAMILY_OF[$old_tool]=$family
  ACTION_OF[$old_tool]=$action
done < <(py actions)

# --------------------------------------------------------------------------
# Bookkeeping
# --------------------------------------------------------------------------
n_pass=0
n_fail=0
n_warn=0
n_skip=0

pass() { printf 'PASS  %s\n' "$1"; n_pass=$((n_pass + 1)); }
fail() { printf 'FAIL  %s -- %s\n' "$1" "$2"; n_fail=$((n_fail + 1)); }
warn() { printf 'WARN  %s -- %s\n' "$1" "$2"; n_warn=$((n_warn + 1)); }
skip() { printf 'SKIP  %s -- %s\n' "$1" "$2"; n_skip=$((n_skip + 1)); }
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
trap cleanup EXIT

# --------------------------------------------------------------------------
# Run identity, test tokens, and (managed mode) the server under test.
# --------------------------------------------------------------------------
RUN=$(date +%s)
ISSUER=${CLUBD_ISSUER:-https://team.example.com}
AUDIENCE=${CLUBD_AUDIENCE:-club-conformance}
CLUBD_BIN=${CLUBD_BIN:-}
MANAGED=0
DATA=
SERVER_LOG=
SERVER_PID=
ENFORCE_PID=
LAST_PID=

b64url() { base64 -w0 | tr '+/' '-_' | tr -d '='; }

# token_with <payload json>: header.payload.signature, the signature made up.
token_with() {
  local head
  head=$(printf '{"alg":"RS256","kid":"conformance-kid","typ":"JWT"}' | b64url)
  printf '%s.%s.%s' "$head" "$(printf '%s' "$1" | b64url)" "$(printf 'not-a-real-signature' | b64url)"
}

# mktoken <email>: a compact JWT whose payload carries the email.
mktoken() {
  local now
  now=$(date +%s)
  token_with "$(printf '{"email":"%s","iss":"%s","aud":["%s"],"iat":%s,"exp":%s}' \
    "$1" "$ISSUER" "$AUDIENCE" "$now" "$((now + 3600))")"
}

stop_server() { # <pid> [signal]
  kill "-${2:-TERM}" "$1" 2>/dev/null
  { wait "$1"; } 2>/dev/null
  return 0
}

cleanup() {
  [ -z "$SERVER_PID" ] || stop_server "$SERVER_PID" KILL
  [ -z "$ENFORCE_PID" ] || stop_server "$ENFORCE_PID" KILL
  py rmtree "$T"
}

start_server() { # <dir> <port> <credentials file> <log file>; sets LAST_PID
  "$CLUBD_BIN" serve --dir "$1" --port "$2" --credentials "$3" >"$4" 2>&1 &
  LAST_PID=$!
}

wait_ready() { # <url> <pid>
  local i
  for i in $(seq 1 150); do
    kill -0 "$2" 2>/dev/null || return 1
    if curl -s -o /dev/null --max-time 2 "$1" 2>/dev/null; then
      return 0
    fi
    sleep 0.2
  done
  return 1
}

# refuses <name> <exit code> <message regex> <value that must not be printed> <clubd args...>
refuses() {
  local name=$1 want=$2 pattern=$3 leak=$4 out rc
  shift 4
  out=$(timeout 10 "$CLUBD_BIN" "$@" 2>&1 </dev/null)
  rc=$?
  if [ "$rc" != "$want" ]; then
    fail "$name" "exit code $rc, expected $want; output: $(printf '%s' "$out" | head -c 200)"
  elif ! printf '%s\n' "$out" | grep -Eq -- "$pattern"; then
    fail "$name" "output '$(printf '%s' "$out" | head -c 200)' does not match $pattern"
  elif [ -n "$leak" ] && printf '%s' "$out" | grep -Fq -- "$leak"; then
    fail "$name" "the message repeats a value from the file"
  else
    pass "$name"
  fi
}

write_credentials() { # <file> <lines...>
  local file=$1
  shift
  printf '%s\n' "$@" >"$file"
}

if [ -n "$CLUBD_BIN" ]; then
  if [ ! -x "$CLUBD_BIN" ]; then
    printf 'CLUBD_BIN is not an executable file: %s\n' "$CLUBD_BIN" >&2
    exit 2
  fi
  case $ORIGIN in
    http://127.0.0.1:*|http://localhost:*) ;;
    *) printf 'managed mode (CLUBD_BIN) needs a loopback URL such as http://127.0.0.1:8080/mcp\n' >&2; exit 2 ;;
  esac
  if [ "$ENDPOINT_PATH" != /mcp ]; then
    printf 'managed mode serves /mcp; the URL path is %s\n' "${ENDPOINT_PATH:-empty}" >&2
    exit 2
  fi
  MANAGED=1
  PORT=${ORIGIN##*:}
  DATA=$T/data
  SERVER_LOG=$T/clubd.log
  if curl -s -o /dev/null --max-time 2 "$URL" 2>/dev/null; then
    printf 'something already answers on %s; managed mode needs a free port\n' "$URL" >&2
    exit 2
  fi

  # Start-up refusals: the credentials file is required and checked before anything listens.
  CRED_OK=$T/cred-ok.env
  write_credentials "$CRED_OK" "ACCESS_MODE=log" "ACCESS_ISSUER=$ISSUER" "ACCESS_AUDIENCE=$AUDIENCE"
  RD=$T/refuse-1
  refuses "[startup] no credentials file: exit 1, 'the credentials file lacks ACCESS_ISSUER'" 1 \
    '^clubd: the credentials file lacks ACCESS_ISSUER$' '' serve --dir "$RD" --port "$(py freeport)"
  RD=$T/refuse-2
  refuses "[startup] a credentials file that does not exist: exit 1, 'cannot read the credentials file'" 1 \
    '^clubd: cannot read the credentials file$' '' serve --dir "$RD" --port "$(py freeport)" --credentials "$T/no-such-file.env"
  write_credentials "$T/cred-noissuer.env" "ACCESS_MODE=log" "ACCESS_AUDIENCE=$AUDIENCE" "OTHER_KEY=1"
  RD=$T/refuse-3
  refuses "[startup] no ACCESS_ISSUER in the file: exit 1, 'lacks ACCESS_ISSUER'" 1 \
    '^clubd: the credentials file lacks ACCESS_ISSUER$' '' serve --dir "$RD" --port "$(py freeport)" --credentials "$T/cred-noissuer.env"
  write_credentials "$T/cred-noaud.env" "ACCESS_MODE=log" "ACCESS_ISSUER=$ISSUER"
  RD=$T/refuse-4
  refuses "[startup] no ACCESS_AUDIENCE in the file: exit 1, 'lacks ACCESS_AUDIENCE'" 1 \
    '^clubd: the credentials file lacks ACCESS_AUDIENCE$' '' serve --dir "$RD" --port "$(py freeport)" --credentials "$T/cred-noaud.env"
  write_credentials "$T/cred-badmode.env" "ACCESS_MODE=permissive" "ACCESS_ISSUER=$ISSUER" "ACCESS_AUDIENCE=$AUDIENCE"
  RD=$T/refuse-5
  refuses "[startup] ACCESS_MODE other than log or enforce: exit 1, 'ACCESS_MODE must be log or enforce'" 1 \
    '^clubd: ACCESS_MODE must be log or enforce$' 'permissive' serve --dir "$RD" --port "$(py freeport)" --credentials "$T/cred-badmode.env"
  write_credentials "$T/cred-badissuer.env" "ACCESS_MODE=log" "ACCESS_ISSUER=http://plain-host.example.com" "ACCESS_AUDIENCE=$AUDIENCE"
  RD=$T/refuse-6
  refuses "[startup] ACCESS_ISSUER that is not https://host: exit 1, names the key, not the value" 1 \
    '^clubd: ACCESS_ISSUER must be https:// followed by a host name$' 'plain-host' serve --dir "$RD" --port "$(py freeport)" --credentials "$T/cred-badissuer.env"
  write_credentials "$T/cred-badaud.env" "ACCESS_MODE=log" "ACCESS_ISSUER=$ISSUER" \
    "ACCESS_AUDIENCE=$(printf 'z%.0s' $(seq 1 129))"
  RD=$T/refuse-7
  refuses "[startup] ACCESS_AUDIENCE of 129 characters: exit 1, names the key, not the value" 1 \
    '^clubd: ACCESS_AUDIENCE must be 1 to 128 printable ASCII characters$' 'zzzzzzzzzz' serve --dir "$RD" --port "$(py freeport)" --credentials "$T/cred-badaud.env"
  write_credentials "$T/cred-badline.env" "# a comment" "this line is not a key and holds SECRETVALUE42" "ACCESS_MODE=log"
  RD=$T/refuse-8
  refuses "[startup] a malformed credentials line: exit 1, names the line, never the value" 1 \
    '^clubd: the credentials file is invalid at line 2: ' 'SECRETVALUE42' serve --dir "$RD" --port "$(py freeport)" --credentials "$T/cred-badline.env"
  RD=$T/refuse-9
  refuses "[startup] serve without --port: usage line on standard error, exit 2" 2 \
    '^usage: clubd serve ' '' serve --dir "$T/refuse-9" --credentials "$CRED_OK"
  refuses "[startup] import without a file: usage line, exit 2" 2 \
    '^usage: clubd ' '' import --dir "$T/refuse-10"

  mkdir -p "$DATA"
  start_server "$DATA" "$PORT" "$CRED_OK" "$SERVER_LOG"
  SERVER_PID=$LAST_PID
  if ! wait_ready "$URL" "$SERVER_PID"; then
    printf 'clubd did not start; its output:\n' >&2
    head -c 2000 "$SERVER_LOG" >&2
    exit 2
  fi
  if grep -Eq "^serving http://127\.0\.0\.1:$PORT/mcp, events replayed 0, torn bytes cut 0\$" "$SERVER_LOG"; then
    pass "[startup] a valid credentials file starts the service: 'serving http://127.0.0.1:$PORT/mcp, events replayed 0, torn bytes cut 0'"
  else
    fail "[startup] a valid credentials file starts the service" "log: $(head -c 300 "$SERVER_LOG")"
  fi
fi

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
# Club helpers: one tool call as a named caller, and checks on its answer.
# --------------------------------------------------------------------------
MAXTEXT=0
ALLTEXTS=$T/alltexts
: >"$ALLTEXTS"
CALLER_HDR=(-H "Cf-Access-Jwt-Assertion: $(mktoken "conf-wave1-$RUN@example.com")")

A_NAME=conf-a-$RUN
B_NAME=conf-b-$RUN
C_NAME=conf-c-$RUN
A=$A_NAME@example.com
B=$B_NAME@example.com
C=$C_NAME@example.com

# tcall_raw <tag> <caller> <name> [arguments json] [extra curl arguments...]: one tools/call of <name>.
tcall_raw() {
  local tag=$1 who=$2 name=$3 args=${4:-'{}'}
  local extra=("${@:5}")
  local who_hdr=()
  case $who in
    -) ;;
    raw:*) who_hdr=(-H "Cf-Access-Jwt-Assertion: ${who#raw:}") ;;
    *) who_hdr=(-H "Cf-Access-Jwt-Assertion: $(mktoken "$who")") ;;
  esac
  if [ "$ERAS" = modern ]; then
    mpost "$tag" tools/call '{"jsonrpc":"2.0","id":60,"method":"tools/call","params":{"name":"'"$name"'","arguments":'"$args"','"$META"'}}' \
      -H "Mcp-Name: $name" ${who_hdr[@]+"${who_hdr[@]}"} ${extra[@]+"${extra[@]}"}
  else
    lpost "$tag" '{"jsonrpc":"2.0","id":60,"method":"tools/call","params":{"name":"'"$name"'","arguments":'"$args"'}}' \
      ${who_hdr[@]+"${who_hdr[@]}"} ${extra[@]+"${extra[@]}"}
  fi
}

# with_action <action> <arguments json>: the arguments with "action" added as their first member.
with_action() {
  case $2 in
    '{}') printf '{"action":"%s"}' "$1" ;;
    '{'*) printf '{"action":"%s",%s' "$1" "${2#\{}" ;;
    *) printf '%s' "$2" ;;
  esac
}

# tcall <tag> <caller> <tool> [arguments json] [extra curl arguments...]
# <tool> is an operation's old tool name: it is sent as its family tool with "action" (see ACTIONS);
# any other name is sent as given (tcall_raw sends every name as given).
# caller: an email (a token for it is sent), '-' for no identity header, raw:<value> for any header value.
# The answer is left in STATUS, HDR and BODY; the text is added to the file that the final checks read.
tcall() {
  local tag=$1 who=$2 name=$3 args=${4:-'{}'} n
  if [ -n "${FAMILY_OF[$name]+set}" ]; then
    tcall_raw "$tag" "$who" "${FAMILY_OF[$name]}" "$(with_action "${ACTION_OF[$name]}" "$args")" "${@:5}"
  else
    tcall_raw "$tag" "$who" "$name" "$args" "${@:5}"
  fi
  if [ "$name" != list_upcoming_events ]; then
    n=$(py note "$BODY" "$HDR" "$ALLTEXTS")
    if [ "${n:-0}" -gt "$MAXTEXT" ]; then
      MAXTEXT=$n
    fi
  fi
}

# ck <name> <python expression over t (tool text), x (isError true), d, r, e>: HTTP 200 and the expression.
ck() {
  if [ "$STATUS" != 200 ]; then
    fail "$1" "HTTP $STATUS${CURL_ERR:+ ($CURL_ERR)}"
  else
    expect "$1" "$2"
  fi
}

# val <python expression>: a value out of the last answer, empty when it is not there.
val() { py get "$BODY" "$HDR" "$1" 2>/dev/null; }

# text_of <tag> -> prints the tool text of a saved answer
person_id() { # <caller> <name>: the person id of a name in the people list
  tcall pid "$1" list_people '{"include_removed":true}'
  val "re.search(r'person (\\d+): $2;', t).group(1)"
}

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
  FIRST_ARGS=$(py get "$BODY" "$HDR" "json.dumps({'action': r['tools'][0]['inputSchema']['properties']['action']['enum'][0]})" 2>/dev/null || echo '{}')

  if [ -z "$MODERN_TOOL" ]; then
    fail "[modern] tools/call of the first listed tool" "no tool name available from tools/list"
  else
    TOOL_JSON=$(py jstr "$MODERN_TOOL")
    TOOL_HDR=$(py mcpname "$MODERN_TOOL")
    CALL='{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":'"$TOOL_JSON"',"arguments":'"$FIRST_ARGS"','"$META"'}}'

    mpost m-call tools/call "$CALL" -H "Mcp-Name: $TOOL_HDR" "${CALLER_HDR[@]}"
    check_status "[modern] tools/call '$MODERN_TOOL' with $FIRST_ARGS returns 200" 200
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
  FIRST_ARGS=$(py get "$BODY" "$HDR" "json.dumps({'action': r['tools'][0]['inputSchema']['properties']['action']['enum'][0]})" 2>/dev/null || echo '{}')

  if [ -z "$LEGACY_TOOL" ]; then
    fail "[legacy] tools/call of the first listed tool" "no tool name available from tools/list"
  else
    lpost l-call '{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":'"$(py jstr "$LEGACY_TOOL")"',"arguments":'"$FIRST_ARGS"'}}' "${CALLER_HDR[@]}"
    check_status "[legacy] tools/call '$LEGACY_TOOL' with $FIRST_ARGS returns 200" 200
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
# 5. The tool catalogue: 15 family tools over 15 toolsets (99 actions), stable order, valid
#    schemas, annotations that are the union of each family's actions.
# --------------------------------------------------------------------------
list_any c-list
check_status "[catalog] tools/list returns 200" 200
cp "$BODY" "$T/catalog.b"
cp "$HDR" "$T/catalog.h"
emit_lines < <(py catalog "$BODY" "$HDR" "[catalog]")

list_any c-list2
if cmp -s "$T/catalog.b" "$BODY"; then
  pass "[catalog] a second tools/list returns the same bytes (stable order and text)"
else
  fail "[catalog] a second tools/list returns the same bytes (stable order and text)" "the two answers differ"
fi
list_any c-list3 -H "Cf-Access-Jwt-Assertion: $(mktoken "$A")"
if cmp -s "$T/catalog.b" "$BODY"; then
  pass "[catalog] tools/list does not depend on who asks"
else
  fail "[catalog] tools/list does not depend on who asks" "the answer with a caller token differs"
fi
if [ "$ERAS" = both ]; then
  if [ "$(py sametools "$T/m-list.b" "$T/m-list.h" "$T/l-list.b" "$T/l-list.h" 2>&1)" = same ]; then
    pass "[catalog] both protocol eras list the same tools"
  else
    fail "[catalog] both protocol eras list the same tools" "the tools arrays differ"
  fi
fi

note "[catalog] description lengths (characters): $(py desclen "$T/catalog.b" "$T/catalog.h" | tr '\n' ' ')"

BAD=
for name in $(py required "$T/catalog.b" "$T/catalog.h"); do
  tcall req "$A" "$name" '{}'
  if [ "$STATUS" != 200 ] || ! py chk "$BODY" "$HDR" "x and len(t) > 0" >/dev/null 2>&1; then
    BAD="$BAD $name"
  fi
done
if [ -z "$BAD" ]; then
  pass "[catalog] every tool with required arguments answers {} with a tool error (isError true)"
else
  fail "[catalog] every tool with required arguments answers {} with a tool error (isError true)" "not a tool error:$BAD"
fi

BAD=
while read -r old_tool family action; do
  tcall act "$A" "$old_tool" '{}'
  if [ "$STATUS" != 200 ] || ! py chk "$BODY" "$HDR" "isobj(r) and len(t) > 0" >/dev/null 2>&1; then
    BAD="$BAD $family/$action"
  fi
done < <(py actions)
if [ -z "$BAD" ]; then
  pass "[families] each of the ${#FAMILY_OF[@]} actions answers a call with a tool result"
else
  fail "[families] each of the ${#FAMILY_OF[@]} actions answers a call with a tool result" "no tool result:$BAD"
fi
tcall_raw fam-missing "$A" people '{"name":"Nobody"}'
ck "[families] a call without action is a tool error that lists the actions" \
  "x and t == 'action: required; give one of list, add, update, remove.'"
tcall_raw fam-unknown "$A" sync '{"action":"now"}'
ck "[families] an unknown action is a tool error that lists the actions" \
  "x and t == 'action: give one of status, run.'"
tcall_raw fam-old "$A" list_cash_counts '{}'
ck "[families] an old tool name is a tool error that names its family and action" \
  "x and t == 'Unknown tool list_cash_counts: it is now the tool cash with action counts.'"
tcall_raw fam-strip "$A" cash '{"action":"counts","colour":"red"}'
ck "[families] the action's own argument check still names an unknown argument" "x and 'colour' in t"
tcall_raw fam-unknown3 "$A" bank '{"action":"pay"}'
ck "[families] an unknown bank action lists the six bank actions" \
  "x and t == 'action: give one of card_income, wallet, request_payment, list_requests, mark_paid, cancel_request.'"
tcall_raw fam-old3 "$A" list_invoices '{}'
ck "[families] the old name of a wave 3 tool names its family and action" \
  "x and t == 'Unknown tool list_invoices: it is now the tool invoices with action list.'"
tcall_raw fam-old4 "$A" mark_notification_done '{"notification_id":1}'
ck "[families] an old notifications name runs nothing and names its family and action" \
  "x and t == 'Unknown tool mark_notification_done: it is now the tool notifications with action mark_done.'"

# --------------------------------------------------------------------------
# 6. The caller: Cf-Access-Jwt-Assertion (a compact JWT with an email claim).
# --------------------------------------------------------------------------
tcall id-none - list_people '{}'
ck "[identity] tools/call without the identity header: 200, isError true, 'Refused: no signed-in caller.'" \
  "x and t.startswith('Refused: no signed-in caller.')"
tcall id-none-w - request_feature '{"title":"Anonymous heaters '$RUN'"}'
ck "[identity] a write without the identity header is refused the same way" \
  "x and t.startswith('Refused: no signed-in caller.')"

BAD=
for header in garbage a.b.c only.two '....' 'eyJhbGciOiJSUzI1NiJ9.e30.c2ln' "$(token_with '{"sub":"someone"}')" "$(token_with '{"email":42}')" "$(token_with '[1,2]')"; do
  tcall id-bad "raw:$header" list_people '{}'
  if [ "$STATUS" != 200 ] || ! py chk "$BODY" "$HDR" "x and t.startswith('Refused: no signed-in caller.')" >/dev/null 2>&1; then
    BAD="$BAD [${header%%.*}...]"
  fi
done
if [ -z "$BAD" ]; then
  pass "[identity] malformed tokens, tokens without a usable email claim: 'Refused: no signed-in caller.' (8 variants)"
else
  fail "[identity] malformed tokens, tokens without a usable email claim: 'Refused: no signed-in caller.' (8 variants)" "other answer for:$BAD"
fi
tcall id-badmail "raw:$(token_with '{"email":"not an address"}')" list_people '{}'
ck "[identity] a token whose email cannot be used: 'Refused: the sign-in email cannot be used here.'" \
  "x and t.startswith('Refused: the sign-in email cannot be used here.')"

list_any id-list -H 'Cf-Access-Jwt-Assertion: garbage'
if [ "$STATUS" = 200 ]; then
  expect "[identity] tools/list is served to a caller with a malformed token" "isobj(r) and islist(r.get('tools'))"
else
  fail "[identity] tools/list is served to a caller with a malformed token" "HTTP $STATUS"
fi
list_any id-list-n
if [ "$STATUS" = 200 ]; then
  expect "[identity] tools/list is served to a caller without a token" "isobj(r) and islist(r.get('tools'))"
else
  fail "[identity] tools/list is served to a caller without a token" "HTTP $STATUS"
fi

tcall id-case - list_people '{}' -H "cf-access-jwt-assertion: $(mktoken "$A")"
ck "[identity] the header name is matched without regard to case" "not x and t.startswith('Active people: ')"
tcall id-long "raw:$(printf 'a%.0s' $(seq 1 20000))" list_people '{}'
if [ "$STATUS" = 431 ] || [ "$STATUS" = 400 ]; then
  pass "[identity] an identity header of 20,000 bytes is refused with $STATUS before any tool runs"
else
  fail "[identity] an identity header of 20,000 bytes is refused with 431" "HTTP $STATUS"
fi
tcall id-alive "$A" list_people '{}'
ck "[identity] the server answers the next request after the oversized header" "not x and t.startswith('Active people: ')"
if [ "$ERAS" != legacy ]; then
  mpost id-m-none tools/call '{"jsonrpc":"2.0","id":62,"method":"tools/call","params":{"name":"people","arguments":{"action":"list"},'"$META"'}}' -H 'Mcp-Name: people'
  ck "[identity] 2026-07-28 era, no identity header: 'Refused: no signed-in caller.' with resultType complete" \
    "x and t.startswith('Refused: no signed-in caller.') and r.get('resultType') == 'complete'"
  mpost id-m-tok tools/call '{"jsonrpc":"2.0","id":63,"method":"tools/call","params":{"name":"people","arguments":{"action":"list"},'"$META"'}}' \
    -H 'Mcp-Name: people' -H "Cf-Access-Jwt-Assertion: $(mktoken "$A")"
  ck "[identity] 2026-07-28 era with a token: the people list, resultType complete" \
    "not x and t.startswith('Active people: ') and r.get('resultType') == 'complete'"
else
  skip "[identity] 2026-07-28 era caller checks" "MCP_ERAS=legacy"
fi

tcall id-count "$A" list_people '{}'
ck "[identity] a signed-in caller is added to the people list on first sight, named by the text before the @" \
  "not x and re.search(r'^person \d+: $A_NAME; email $A; active', t, re.M) is not None"
ACTIVE_BEFORE=$(val "re.match(r'Active people: (\d+)\.', t).group(1)")
tcall id-count2 - list_people '{}'
tcall id-count3 "raw:garbage" list_people '{}'
tcall id-count4 "$A" list_people '{}'
ACTIVE_AFTER=$(val "re.match(r'Active people: (\d+)\.', t).group(1)")
if [ -n "$ACTIVE_BEFORE" ] && [ "$ACTIVE_BEFORE" = "$ACTIVE_AFTER" ]; then
  pass "[identity] refused calls add nobody to the people list"
else
  fail "[identity] refused calls add nobody to the people list" "active people $ACTIVE_BEFORE then $ACTIVE_AFTER"
fi

# Two callers are told apart: each sees their own entries where a tool is caller-specific.
tcall who-a "$A" my_shifts '{}'
ck "[callers] my_shifts for caller A names A" "not x and re.match(r'0 upcoming shifts for $A_NAME \(#\d+\)\.', t) is not None"
A_ID=$(val "re.search(r'\(#(\d+)\)', t).group(1)")
tcall who-b "$B" my_shifts '{}'
ck "[callers] my_shifts for caller B names B" "not x and re.match(r'0 upcoming shifts for $B_NAME \(#\d+\)\.', t) is not None"
B_ID=$(val "re.search(r'\(#(\d+)\)', t).group(1)")
if [ -n "$A_ID" ] && [ -n "$B_ID" ] && [ "$A_ID" != "$B_ID" ]; then
  pass "[callers] two different emails are two different people (#$A_ID and #$B_ID)"
else
  fail "[callers] two different emails are two different people" "ids '$A_ID' and '$B_ID'"
fi
tcall who-a2 "$(printf '%s' "$A" | tr 'a-z' 'A-Z')" my_shifts '{}'
ck "[callers] the same email in capitals is the same person" "re.search(r'\(#$A_ID\)', t) is not None"

# --------------------------------------------------------------------------
# 7. Feedback, end to end: request, list, get, comment, status, history, edit, withdraw.
# --------------------------------------------------------------------------
FB_TITLE="Conformance heaters $RUN"
tcall fb-add "$A" request_feature '{"title":"'"$FB_TITLE"'","body":"Line one.\nLine two."}'
ck "[feedback] request_feature answers 'Added R-n.' and the request line (idea, by A)" \
  "not x and re.match(r'Added R-\d+\.\n', t) is not None and re.search(r'feature idea since \d{4}-\d{2}-\d{2} NEW: $FB_TITLE \| by $A_NAME on ', t) is not None"
FB_ID=$(val "re.match(r'Added (R-\d+)\.', t).group(1)")
tcall fb-bug "$B" report_bug '{"title":"Conformance leak '$RUN'","body":"The tap drips."}'
ck "[feedback] report_bug answers 'Added R-n.' with status reported, by B" \
  "not x and re.match(r'Added R-\d+\.\n', t) is not None and re.search(r'bug reported since .* \| by $B_NAME on ', t) is not None"
BUG_ID=$(val "re.match(r'Added (R-\d+)\.', t).group(1)")
if [ -n "$FB_ID" ] && [ -n "$BUG_ID" ] && [ "$FB_ID" != "$BUG_ID" ]; then
  pass "[feedback] two requests get two different ids ($FB_ID, $BUG_ID)"
else
  fail "[feedback] two requests get two different ids" "'$FB_ID' and '$BUG_ID'"
fi
tcall fb-anon-list "$C" list_requests '{}'
ck "[feedback] list_requests shows both, and the refused anonymous request is not there" \
  "not x and re.match(r'\d+ requests? match(es)? status=any kind=any author=anyone; showing ', t) is not None and '$FB_ID feature idea' in t and '$BUG_ID bug reported' in t and 'Anonymous heaters $RUN' not in t"
tcall fb-list-bug "$C" list_requests '{"kind":"bug"}'
ck "[feedback] list_requests kind=bug shows the bug and not the feature" \
  "not x and 'kind=bug' in t and '$BUG_ID bug' in t and '$FB_ID ' not in t"
tcall fb-list-mine "$A" list_requests '{"mine":true}'
ck "[feedback] list_requests mine=true shows A's request and not B's" \
  "not x and 'author=you' in t and '$FB_ID feature' in t and '$BUG_ID ' not in t"
tcall fb-list-mine-b "$B" list_requests '{"mine":true}'
ck "[feedback] list_requests mine=true for B shows B's request and not A's" \
  "not x and '$BUG_ID bug' in t and '$FB_ID ' not in t"

tcall fb-get "$B" get_request '{"id":"'"$FB_ID"'"}'
ck "[feedback] get_request: title, status, author, body lines, history of one, no comments" \
  "not x and t.startswith('$FB_ID feature: $FB_TITLE\nStatus: idea since ') and re.search(r'\nAuthor: $A_NAME, created \d{4}-\d{2}-\d{2} \d{2}:\d{2}\n', t) and '\nBody:\n  Line one.\n  Line two.\n' in t and re.search(r'\nHistory \(1\):\n- \d{4}-\d{2}-\d{2} \d{2}:\d{2} $A_NAME: created as idea\n', t) and t.endswith('Comments: none\n')"
GAP=$(py localgap "$(val "re.search(r'created [0-9 :-]+', t).group(0)")")
if [ -n "$GAP" ] && [ "$GAP" != none ] && [ "$GAP" -le 180 ]; then
  pass "[feedback] the creation time is shown in local time (within 3 minutes of now at UTC+2/+3)"
else
  fail "[feedback] the creation time is shown in local time (within 3 minutes of now at UTC+2/+3)" "off by ${GAP:-?} seconds"
fi
tcall fb-comment "$B" comment_on_request '{"id":"'"$FB_ID"'","text":"Nice idea, +1"}'
ck "[feedback] comment_on_request: 'Comment added to R-n.' and the request shows 1 comment" \
  "not x and t.startswith('Comment added to $FB_ID.\n$FB_ID ') and '1 comment, last ' in t"
tcall fb-get2 "$A" get_request '{"id":"'"$FB_ID"'"}'
ck "[feedback] get_request shows the comment with B's name" \
  "not x and re.search(r'\nComments 1-1 of 1, oldest first:\n- \d{4}-\d{2}-\d{2} \d{2}:\d{2} $B_NAME: Nice idea, \+1\n', t) is not None"
tcall fb-status "$B" set_request_status '{"id":"'"$FB_ID"'","status":"planned","note":"next month"}'
ck "[feedback] set_request_status: 'Status of R-n: idea -> planned.' and the line says (was idea) MOVED" \
  "not x and t.startswith('Status of $FB_ID: idea -> planned.\n') and 'planned since ' in t and '(was idea)' in t and 'MOVED' in t"
tcall fb-get3 "$A" get_request '{"id":"'"$FB_ID"'"}'
ck "[feedback] the history lists both changes with the right author names" \
  "not x and re.search(r'\nHistory \(2\):\n- [0-9 :-]+ $A_NAME: created as idea\n- [0-9 :-]+ $B_NAME: idea -> planned; note: next month\n', t) is not None and 'Status: planned since ' in t"
tcall fb-status-bad "$B" set_request_status '{"id":"'"$FB_ID"'","status":"open"}'
ck "[feedback] set_request_status refuses 'open': a tool error that lists the statuses" "x and 'status must be one of' in t"
tcall fb-edit-b "$B" edit_request '{"id":"'"$FB_ID"'","title":"Hijacked"}'
ck "[feedback] edit_request by someone else: 'Refused: only the author ...'" "x and t.startswith('Refused: only the author of $FB_ID, $A_NAME,')"
tcall fb-edit-a "$A" edit_request '{"id":"'"$FB_ID"'","title":"'"$FB_TITLE"' edited"}'
ck "[feedback] edit_request by the author: 'Edited R-n (the title).'" \
  "not x and t.startswith('Edited $FB_ID (the title).\n') and '$FB_TITLE edited' in t"
tcall fb-withdraw-b "$B" withdraw_request '{"id":"'"$FB_ID"'"}'
ck "[feedback] withdraw_request by someone else is refused with 'Refused: '" "x and t.startswith('Refused: ')"
tcall fb-withdraw-a "$A" withdraw_request '{"id":"'"$FB_ID"'","note":"later"}'
ck "[feedback] withdraw_request by the author: 'Withdrawn R-n.' and status withdrawn" \
  "not x and t.startswith('Withdrawn $FB_ID.\n') and ' withdrawn since ' in t"
tcall fb-none "$A" get_request '{"id":"R-4000000"}'
ck "[feedback] get_request of an id that does not exist: a tool error that names the argument" "x and t.startswith('id: ')"
tcall fb-long "$A" comment_on_request '{"id":"'"$BUG_ID"'","text":"'"$(printf 'y%.0s' $(seq 1 1025))"'"}'
ck "[feedback] a comment of 1,025 bytes is a tool error that names the limit" "x and 'text is too long' in t and '1024' in t"
tcall fb-after-bad "$B" get_request '{"id":"'"$BUG_ID"'"}'
ck "[feedback] the refused long comment was not stored" "not x and t.endswith('Comments: none\n')"

# --------------------------------------------------------------------------
# 8. People.
# --------------------------------------------------------------------------
P_NAME="Conformance Person $RUN"
P_EMAIL=conf-p-$RUN@example.com
tcall pe-list "$A" list_people '{}'
PEOPLE_BEFORE=$(val "re.match(r'Active people: (\d+)\.', t).group(1)")
tcall pe-add "$A" add_person '{"name":"'"$P_NAME"'","email":"'"$P_EMAIL"'"}'
ck "[people] add_person: 'Added.' and the person line" \
  "not x and re.match(r'Added\.\nperson \d+: $P_NAME; email $P_EMAIL; active\n', t) is not None"
P_ID=$(val "re.search(r'person (\d+):', t).group(1)")
tcall pe-list2 "$B" list_people '{}'
ck "[people] list_people counts the new person and shows the line" \
  "not x and int(re.match(r'Active people: (\d+)\.', t).group(1)) == ${PEOPLE_BEFORE:-0} + 1 and 'person $P_ID: $P_NAME; email $P_EMAIL; active' in t"
CYR_NAME=$(printf '\xd0\x98\xd0\xb2\xd0\xb0\xd0\xbd %s' "$RUN")
tcall pe-cyr "$A" add_person '{"name":"'"$CYR_NAME"'","email":"cyr-'"$RUN"'@example.com"}'
ck "[people] a Cyrillic name is stored and shown byte for byte" "not x and t.startswith('Added.\nperson ') and '$CYR_NAME; email cyr-$RUN@example.com; active' in t"
tcall pe-dup "$A" add_person '{"name":"Someone Else","email":"'"$P_EMAIL"'"}'
ck "[people] the same email twice: 'Refused: the email ... already belongs to person N.'" \
  "x and t.startswith('Refused: the email $P_EMAIL already belongs to person $P_ID.')"
tcall pe-badmail "$A" add_person '{"name":"No Mail","email":"no-at-sign"}'
ck "[people] an email without @ is a tool error that names the argument" "x and t.startswith('email must look like ')"
tcall pe-noname "$A" add_person '{"email":"x'"$RUN"'@example.com"}'
ck "[people] add_person without a name: 'name is required'" "x and t == 'name is required'"
tcall pe-ren "$A" update_person '{"person":'"$P_ID"',"name":"'"$P_NAME"' Renamed"}'
ck "[people] update_person renames: 'Updated.' and the new line" \
  "not x and t.startswith('Updated.\nperson $P_ID: $P_NAME Renamed; email $P_EMAIL; active')"
tcall pe-same "$A" update_person '{"person":'"$P_ID"',"name":"'"$P_NAME"' Renamed"}'
ck "[people] update_person with the same name: 'No change.'" "not x and t.startswith('No change.\n')"
tcall pe-nothing "$A" update_person '{"person":'"$P_ID"'}'
ck "[people] update_person with nothing to change: 'give name, email or both'" "x and t == 'give name, email or both'"
tcall pe-nobody "$A" update_person '{"person":4000000000,"name":"Ghost"}'
ck "[people] update_person of a person who does not exist: 'Refused: there is no person N.'" "x and t.startswith('Refused: there is no person 4000000000.')"
tcall pe-rm "$A" remove_person '{"person":'"$P_ID"'}'
ck "[people] remove_person: 'Removed.' and the line says removed" \
  "not x and t.startswith('Removed.\nperson $P_ID: ') and t.rstrip().endswith('; removed')"
tcall pe-rm2 "$A" remove_person '{"person":'"$P_ID"'}'
ck "[people] remove_person again: 'Already removed.'" "not x and t.startswith('Already removed.\n')"
tcall pe-upd-rm "$A" update_person '{"person":'"$P_ID"',"name":"Back"}'
ck "[people] update_person of a removed person: 'Refused: person N is removed and cannot be changed.'" \
  "x and t.startswith('Refused: person $P_ID is removed and cannot be changed.')"
tcall pe-list3 "$A" list_people '{}'
ck "[people] list_people no longer shows the removed person (the Cyrillic one added meanwhile is counted)" \
  "not x and 'person $P_ID:' not in t and int(re.match(r'Active people: (\d+)\.', t).group(1)) == ${PEOPLE_BEFORE:-0} + 1"
tcall pe-list4 "$A" list_people '{"include_removed":true}'
ck "[people] list_people include_removed shows the removed person with its totals line" \
  "not x and re.match(r'People: \d+ \(\d+ active, \d+ removed\)\.', t) is not None and re.search(r'^person $P_ID: .*; removed\n', t, re.M) is not None"
tcall pe-arg "$A" list_people '{"include_removed":"yes"}'
ck "[people] include_removed must be true or false" "x and t == 'include_removed must be true or false'"

# --------------------------------------------------------------------------
# 9. Money: a forecast is set and read back through get_night_income.
# --------------------------------------------------------------------------
FDATE=$(py futuredate "$RUN" 2050)
FDATE2=$(py futuredate "$((RUN + 1))" 2050)
tcall mo-none "$A" get_night_income '{"date":"'"$FDATE"'"}'
ck "[money] a night with no forecast: 'Forecast: none.'" \
  "not x and t.startswith('Night $FDATE (') and 'not started' in t and 'No income recorded.' in t and 'Forecast: none' in t"
tcall mo-set "$A" set_night_forecast '{"date":"'"$FDATE"'","expected":1200.5,"low":900,"high":1500,"bar":700,"door":400}'
ck "[money] set_night_forecast: 'Set.' and the forecast as stored (EUR with two decimals, made by hand, local time)" \
  "not x and re.match(r'Set\.\nForecast for night $FDATE \(\w+day\): 1200\.50 EUR \(low 900\.00, high 1500\.00; bar 700\.00, door 400\.00\), made \d{4}-\d{2}-\d{2} \d{2}:\d{2} by hand', t) is not None"
tcall mo-get "$B" get_night_income '{"date":"'"$FDATE"'"}'
ck "[money] get_night_income reads the forecast back, whoever asks" \
  "not x and 'Forecast 1200.50 EUR (low 900.00, high 1500.00; bar 700.00, door 400.00), made ' in t"
tcall mo-set2 "$A" set_night_forecast '{"date":"'"$FDATE"'","expected":1300}'
ck "[money] a second forecast for the night: 'Set; it replaces the forecast ... (expected 1200.50 EUR).'" \
  "not x and re.match(r'Set; it replaces the forecast made \d{4}-\d{2}-\d{2} \d{2}:\d{2} by hand \(expected 1200\.50 EUR\)\.\n', t) is not None and '1300.00 EUR' in t"
tcall mo-get2 "$A" get_night_income '{"date":"'"$FDATE"'"}'
ck "[money] get_night_income shows the replaced forecast" "not x and 'Forecast 1300.00 EUR' in t and '1200.50' not in t"
tcall mo-list "$A" list_income '{"from_date":"'"$FDATE"'","to_date":"'"$FDATE2"'"}'
ck "[money] list_income of the range lists the forecast night and its totals" \
  "not x and re.match(r'1 nights? from $FDATE to $FDATE2 with income, a forecast or an event\.', t) is not None and re.search(r'^$FDATE \w{3} \| not started \| no income \| forecast 1300\.00 \| no events\n', t, re.M) is not None and 'Totals over 1 night' in t"
tcall mo-bad1 "$A" set_night_forecast '{"date":"'"$FDATE"'","expected":100,"low":200}'
ck "[money] low above expected is a tool error that names the argument" "x and t.strip() == 'low: must not be above expected.'"
tcall mo-bad2 "$A" set_night_forecast '{"date":"'"$FDATE"'","expected":"12,5"}'
ck "[money] expected as a string is a tool error that names the argument" "x and t.startswith('expected: give euro as a number')"
tcall mo-bad3 "$A" get_night_income '{"date":"2026-13-45"}'
ck "[money] a date that is not a date: 'date: give a night as YYYY-MM-DD ...'" "x and t.startswith('date: give a night as YYYY-MM-DD')"
tcall mo-bad4 "$A" set_night_forecast '{"date":"'"$FDATE"'"}'
ck "[money] a forecast without expected: 'expected: required.'" "x and t.strip() == 'expected: required.'"
tcall mo-after "$A" get_night_income '{"date":"'"$FDATE"'"}'
ck "[money] the refused forecasts left the stored one alone" "not x and 'Forecast 1300.00 EUR' in t"

# --------------------------------------------------------------------------
# 10. Empty mirror: positions, shifts, reservations, products and the outside systems.
# --------------------------------------------------------------------------
POSITION="Bar$RUN"
tcall sh-pos0 "$A" list_positions '{}'
ck "[shifts] list_positions answers with a count line" "not x and re.match(r'\d+ positions?\.', t) is not None"
tcall sh-pos1 "$A" set_position '{"name":"'"$POSITION"'","pay_cents":1500}'
ck "[shifts] set_position adds a position with its pay: 'Added position X (id n).'" \
  "not x and re.match(r'Added position $POSITION \(id \d+\)\.\n  \d+ \| $POSITION \| EUR 15\.00', t) is not None"
tcall sh-pos2 "$A" set_position '{"name":"'"$POSITION"'","pay_cents":1500}'
ck "[shifts] set_position with the same pay: 'Unchanged: position X (id n).'" "not x and t.startswith('Unchanged: position $POSITION (id ')"
tcall sh-pos3 "$A" set_position '{"name":"'"$POSITION"'","pay_cents":1600}'
ck "[shifts] set_position with another pay: 'Changed position X (id n).'" "not x and t.startswith('Changed position $POSITION (id ') and 'EUR 16.00' in t"
tcall sh-pos4 "$B" list_positions '{}'
ck "[shifts] list_positions shows the position at its new pay" "not x and re.search(r'\| $POSITION \| EUR 16\.00', t) is not None"
tcall sh-nodef "$A" set_default_shifts '{"series_id":"00000000-0000-0000-0000-0000dead0001","shifts":[{"position":"'"$POSITION"'","count":2}]}'
ck "[shifts] a default set for a series that is not in the calendar: 'Refused: the series is not in the calendar.'" \
  "x and t.strip() == 'Refused: the series is not in the calendar.'"
tcall sh-nodate "$A" assign_shift '{"date":"2090-01-01","position":"'"$POSITION"'","person":'"$A_ID"'}'
ck "[shifts] assign_shift on a night without an event: a tool error that names the night" "x and t.strip() == 'no event on 2090-01-01'"
tcall sh-noevent "$A" add_shift '{"event_id":"00000000-0000-0000-0000-0000dead0002","position":"'"$POSITION"'"}'
ck "[shifts] add_shift for an event that does not exist: a tool error that names event_id" "x and t.startswith('event_id: ')"
tcall sh-list "$A" list_shifts '{"from_date":"2090-01-01","to_date":"2090-01-07"}'
ck "[shifts] list_shifts over nights with no events: '0 events from ... to ..., 0 shifts, 0 open.'" \
  "not x and t.startswith('0 events from 2090-01-01 to 2090-01-07, 0 shifts, 0 open.')"
tcall sh-defs "$A" list_default_shifts '{}'
ck "[shifts] list_default_shifts answers with a count line" "not x and re.match(r'\d+ series with default shifts\.', t) is not None"

tcall rv-none "$A" list_reservations '{"date":"2090-01-01"}'
ck "[reservations] list_reservations for a night with no events: 'No events on 2090-01-01.'" "not x and t.startswith('No events on 2090-01-01.')"
tcall rv-noargs "$A" list_reservations '{}'
ck "[reservations] list_reservations without event_id or date: a tool error" "x and t.strip() == 'give event_id or date'"
RESV_GHOST=00000000-0000-4000-8000-0000000000aa
tcall rv-get "$A" get_reservation '{"reservation_id":"'"$RESV_GHOST"'"}'
ck "[reservations] get_reservation of an unknown id: a tool error that names reservation_id" "x and t.startswith('reservation_id: ')"
tcall rv-book "$A" book_reservation '{"date":"2090-01-01","table":"B3","party_size":4,"arrival":"22:00","guest_name":"Nobody"}'
ck "[reservations] book_reservation for a night with no event is a tool error that names the night" "x and t.startswith('date: no event on 2090-01-01')"
tcall rv-cancel "$A" cancel_reservation '{"reservation_id":"'"$RESV_GHOST"'","reason":"none"}'
ck "[reservations] cancel_reservation of an unknown id is a tool error, nothing changes" "x and t.startswith('reservation_id: ')"
tcall rv-update "$A" update_reservation '{"reservation_id":"'"$RESV_GHOST"'","table":"B4"}'
ck "[reservations] update_reservation of an unknown id is a tool error, nothing changes" "x and t.startswith('reservation_id: ')"
tcall rv-reinstate "$A" reinstate_reservation '{"reservation_id":"'"$RESV_GHOST"'"}'
ck "[reservations] reinstate_reservation of an unknown id is a tool error, nothing changes" "x and t.startswith('reservation_id: ')"

tcall po-list "$A" list_products '{}'
ck "[products] list_products on an empty mirror: '0 products. The POS menu has not been read yet.'" \
  "not x and t == '0 products. The POS menu has not been read yet.'"
tcall po-cats "$A" list_categories '{}'
ck "[products] list_categories on an empty mirror: '0 categories. The POS menu has not been read yet.'" \
  "not x and t == '0 categories. The POS menu has not been read yet.'"
tcall po-changes "$A" get_product_change '{}'
ck "[products] get_product_change on an empty mirror: '0 changes: nothing is waiting for the POS.'" \
  "not x and t.startswith('0 changes: nothing is waiting for the POS.')"
tcall po-add "$A" add_product '{"name":"Conformance beer","category":"Beer","price_eur":"4.50"}'
ck "[products] add_product with no category on the mirror is a tool error that names the category" "x and t.startswith('unknown category')"
tcall po-update "$A" update_product '{"product_id":"17","name":"Changed"}'
ck "[products] update_product of an unknown product is a tool error" "x and t.startswith('unknown product_id')"
tcall po-remove "$A" remove_product '{"product_id":17}'
ck "[products] remove_product of an unknown product is a tool error" "x and t.startswith('unknown product_id')"
tcall po-restore "$A" restore_product '{"product_id":"new-5"}'
ck "[products] restore_product of an unknown product is a tool error" "x and t.startswith('unknown product_id')"
tcall po-price "$A" add_product '{"name":"X","category":"Beer","price_eur":"4.50","price_cents":450}'
ck "[products] both price forms: 'give the price as price_eur or as price_cents, not both'" \
  "x and t == 'give the price as price_eur or as price_cents, not both'"
tcall po-after "$A" list_products '{}'
ck "[products] the refused changes created nothing" "not x and t == '0 products. The POS menu has not been read yet.'"
tcall pc-add-order "$A" add_category '{"name":"Conformance snacks","order":10000}'
ck "[categories] add_category with an order above 9999: 'order must be a whole number from 0 to 9999'" \
  "x and t == 'order must be a whole number from 0 to 9999'"
tcall pc-add-name "$A" add_category '{"order":3}'
ck "[categories] add_category without a name: 'name is required'" "x and t == 'name is required'"
tcall pc-update-none "$A" update_category '{"category":"Beer"}'
ck "[categories] update_category with neither name nor order: 'give at least one of name and order'" \
  "x and t == 'give at least one of name and order'"
tcall pc-update "$A" update_category '{"category":"Beer","name":"Ale"}'
ck "[categories] update_category of a category not on the empty mirror is a tool error" \
  "x and t == 'unknown category; list_categories shows them'"
tcall pc-remove "$A" remove_category '{"category":"new-1"}'
ck "[categories] remove_category of a category not on the empty mirror is a tool error" \
  "x and t == 'unknown category; list_categories shows them'"
tcall pc-after "$A" list_categories '{}'
ck "[categories] the refused category requests created nothing" \
  "not x and t == '0 categories. The POS menu has not been read yet.'"
tcall pc-changes "$A" get_product_change '{}'
ck "[categories] get_product_change still has nothing waiting: '0 changes: nothing is waiting for the POS.'" \
  "not x and t == '0 changes: nothing is waiting for the POS.'"

tcall sy-status "$A" get_sync_status '{}'
ck "[sync] get_sync_status lists the outside systems; none has ever pulled" \
  "not x and re.match(r'\d+ outside systems?\.\n', t) and all('last successful pull never' in l for l in t.splitlines()[1:]) and len(t.splitlines()) == 1 + int(re.match(r'(\d+)', t).group(1))"
ck "[sync] the point-of-sale adapter says it is not configured" "re.search(r'^pos: .*last failure [0-9 :-]+: not configured; ', t, re.M) is not None or re.search(r'^pos: .*; not configured', t, re.M) is not None"
tcall sy-now "$A" sync_now '{}'
ck "[sync] sync_now is accepted: 'Requested a sync of ...; it runs in the background.' and the status lines" \
  "not x and t.startswith('Requested a sync of ') and '; it runs in the background.\n' in t and re.search(r'^pos: ', t, re.M) is not None"
tcall sy-now-pos "$B" sync_now '{"system":"POS"}'
ck "[sync] sync_now for one system, named in any case: 'Requested a sync of pos; ...'" "not x and t.startswith('Requested a sync of pos; it runs in the background.')"
tcall sy-now-bad "$B" sync_now '{"system":"nonesuch"}'
ck "[sync] sync_now for a system that does not exist: a tool error that lists the names" \
  "x and t.startswith('Bad argument system: no outside system is named \"nonesuch\"; the names are ')"
tcall sy-now-arg "$B" sync_now '{"all":true}'
ck "[sync] sync_now with another argument: 'Bad argument all: sync_now takes only system.'" "x and t == 'Bad argument all: sync_now takes only system.'"
tcall sy-status2 "$A" get_sync_status '{}'
ck "[sync] after sync_now the point-of-sale adapter is still not configured and has pulled nothing" \
  "not x and 'not configured' in t and re.search(r'^pos: last successful pull never;', t, re.M) is not None"
tcall sy-arg "$A" get_sync_status '{"x":1}'
ck "[sync] get_sync_status takes no arguments" "x and t.startswith('Bad argument x: get_sync_status takes no arguments.')"

# --------------------------------------------------------------------------
# 10b. Cash ledger: empty reads, two entries by two callers, wrong amounts, a count with a
#      difference, a void and a second void, the summary, the till booking, the counts.
#      The expected balances are worked from the balance found at the start, so the checks
#      also hold on an external server that already holds lines.
# --------------------------------------------------------------------------
cents_text() { printf '%d.%02d' $(($1 / 100)) $(($1 % 100)); }
CASH_FROM=2090-01-01
CASH_TO=2090-01-07
tcall ca-list0 "$A" list_cash_ledger '{"from_date":"'"$CASH_FROM"'","to_date":"'"$CASH_TO"'"}'
ck "[cash] list_cash_ledger of a range with no lines: 'No lines in the cash ledger from ... to ... Book balance after ...'" \
  "not x and re.match(r'No lines in the cash ledger from $CASH_FROM to $CASH_TO\. Book balance after $CASH_TO: \d+\.\d\d EUR\.\n\$', t) is not None"
tcall ca-bal0 "$A" get_cash_balance '{}'
if [ "$(val "t.startswith('The cash ledger is empty')")" = True ]; then
  ck "[cash] get_cash_balance of an empty ledger: 'The cash ledger is empty: no entries and no counts.'" "not x and t == 'The cash ledger is empty: no entries and no counts.\n'"
  CASH_BASE=0
else
  ck "[cash] get_cash_balance names the balance, the last line's night and the last count" \
    "not x and re.match(r'Book balance now: \d+\.\d\d EUR; the last line is on night \d{4}-\d\d-\d\d\.\nLast count: ', t) is not None"
  CASH_BASE=$(val "int(re.match(r'Book balance now: (\d+)\.(\d\d) EUR', t).group(1)) * 100 + int(re.match(r'Book balance now: (\d+)\.(\d\d) EUR', t).group(2))")
  CASH_BASE=${CASH_BASE:-0}
fi
tcall ca-sum0 "$A" get_cash_summary '{"from_date":"'"$CASH_FROM"'","to_date":"'"$CASH_TO"'"}'
ck "[cash] get_cash_summary of a range with no lines: header, balances, nothing in or out, 'Counts: none.'" \
  "not x and t.startswith('Cash ledger from $CASH_FROM to $CASH_TO (7 nights). Amounts in EUR.\nBook balance before $CASH_FROM: ') and re.search(r'^In 0\.00 in 0 entries; out 0\.00 in 0 entries\.\n', t, re.M) is not None and 'Counts: none.' in t"
tcall ca-cnt0 "$A" list_cash_counts '{"from_date":"'"$CASH_FROM"'","to_date":"'"$CASH_TO"'"}'
ck "[cash] list_cash_counts of a range with no counts: 'No counts from ... to ...'" "not x and t == 'No counts from $CASH_FROM to $CASH_TO.\n'"

CASH_IN=12050
CASH_OUT=4530
CASH_NOTE_CYR='лимони и кафе за бара'
tcall ca-add1 "$A" add_cash_entry '{"direction":"in","amount":120.5,"counterparty":"Guest Example","note":"tips jar emptied"}'
ck "[cash] add_cash_entry in: 'Added entry N.' and the entry line" \
  "not x and re.match(r'Added entry \d+\.\n\d{4}-\d\d-\d\d entry \d+: in 120\.50 \| income/operations \| Guest Example \| balance \d+\.\d\d \| by $A_NAME \d{4}-\d\d-\d\d \d\d:\d\d \| note: tips jar emptied\nBook balance now: \d+\.\d\d EUR\.\n', t) is not None"
CASH_E1=$(val "re.match(r'Added entry (\d+)\.', t).group(1)")
CASH_NIGHT=$(val "re.search(r'^(\d{4}-\d\d-\d\d) entry', t, re.M).group(1)")
CASH_BAL1=$(cents_text $((CASH_BASE + CASH_IN)))
ck "[cash] the balance after the first entry is the balance before plus the amount" "not x and 'balance $CASH_BAL1 | ' in t and t.endswith('Book balance now: $CASH_BAL1 EUR.\n')"
tcall ca-add2 "$B" add_cash_entry '{"direction":"out","amount":45.3,"counterparty":"Dostavchik Ltd","note":"'"$CASH_NOTE_CYR"'","category":"supplies"}'
ck "[cash] add_cash_entry out by another caller: expense/supplies, a Cyrillic note shown byte for byte, recorded by that caller" \
  "not x and re.match(r'Added entry \d+\.\n$CASH_NIGHT entry \d+: out 45\.30 \| expense/supplies \| Dostavchik Ltd \| balance \d+\.\d\d \| by $B_NAME \d{4}-\d\d-\d\d \d\d:\d\d \| note: $CASH_NOTE_CYR\n', t) is not None"
CASH_E2=$(val "re.match(r'Added entry (\d+)\.', t).group(1)")
CASH_BAL2=$(cents_text $((CASH_BASE + CASH_IN - CASH_OUT)))
ck "[cash] the balance after the out entry is lower by its amount" "not x and 'balance $CASH_BAL2 | ' in t and t.endswith('Book balance now: $CASH_BAL2 EUR.\n')"
if [ -n "$CASH_E1" ] && [ -n "$CASH_E2" ] && [ "$CASH_E2" -gt "$CASH_E1" ]; then
  pass "[cash] the second entry has a higher id than the first (#$CASH_E1, #$CASH_E2)"
else
  fail "[cash] the second entry has a higher id than the first" "ids '$CASH_E1' and '$CASH_E2'"
fi
tcall ca-list1 "$B" list_cash_ledger '{"from_date":"'"$CASH_NIGHT"'","to_date":"'"$CASH_NIGHT"'"}'
ck "[cash] list_cash_ledger shows both entries in order with the running balance" \
  "not x and re.search(r'^$CASH_NIGHT entry $CASH_E1: in 120\.50 .* \| balance $CASH_BAL1 \| by $A_NAME ', t, re.M) is not None and re.search(r'^$CASH_NIGHT entry $CASH_E2: out 45\.30 .* \| balance $CASH_BAL2 \| by $B_NAME ', t, re.M) is not None and t.index('entry $CASH_E1:') < t.index('entry $CASH_E2:') and t.endswith('Book balance after $CASH_NIGHT: $CASH_BAL2.\n')"
ck "[cash] the first entry's line says A recorded it and the second says B: two callers are told apart" \
  "not x and ('by $A_NAME' in re.search(r'entry $CASH_E1:.*', t).group(0)) and ('by $B_NAME' in re.search(r'entry $CASH_E2:.*', t).group(0)) and 'by $B_NAME' not in re.search(r'entry $CASH_E1:.*', t).group(0)"
tcall ca-listdir "$A" list_cash_ledger '{"from_date":"'"$CASH_NIGHT"'","to_date":"'"$CASH_NIGHT"'","direction":"out"}'
ck "[cash] list_cash_ledger with direction out lists only the out entry and says so" \
  "not x and ', entries only (direction out)' in t.splitlines()[0] and 'entry $CASH_E2:' in t and 'entry $CASH_E1:' not in t"

tcall ca-before "$A" list_cash_ledger '{"from_date":"'"$CASH_NIGHT"'","to_date":"'"$CASH_NIGHT"'"}'
py get "$BODY" "$HDR" "t" >"$T/cash-before.txt" 2>/dev/null
tcall ca-bad3 "$A" add_cash_entry '{"direction":"in","amount":1.234,"counterparty":"Guest Example","note":"three decimals"}'
ck "[cash] an amount with three decimals is refused and names the argument" "x and t.startswith('amount: give euro as a number from 0.01 to 20000 with at most two decimals')"
tcall ca-badcomma "$A" add_cash_entry '{"direction":"in","amount":"12,50","counterparty":"Guest Example","note":"a comma"}'
ck "[cash] an amount written with a comma (a string) is refused and names the argument" "x and t.startswith('amount: give euro as a number from 0.01 to 20000 with at most two decimals')"
tcall ca-badneg "$A" add_cash_entry '{"direction":"in","amount":-5,"counterparty":"Guest Example","note":"negative"}'
ck "[cash] a negative amount is refused and names the argument" "x and t.startswith('amount: give euro as a number from 0.01 to 20000 with at most two decimals')"
tcall ca-baddir "$A" add_cash_entry '{"direction":"sideways","amount":5,"counterparty":"Guest Example","note":"x"}'
ck "[cash] a direction that is neither in nor out: 'direction: give in or out.'" "x and t.strip() == 'direction: give in or out.'"
tcall ca-nocp "$A" add_cash_entry '{"direction":"in","amount":5,"note":"x"}'
ck "[cash] an entry without a counterparty: 'counterparty: required.'" "x and t.strip() == 'counterparty: required.'"
tcall ca-unk "$A" get_cash_balance '{"colour":"red"}'
ck "[cash] an unknown argument is refused and named: 'unknown argument: colour.'" "x and t.strip() == 'unknown argument: colour.'"
tcall ca-after "$A" list_cash_ledger '{"from_date":"'"$CASH_NIGHT"'","to_date":"'"$CASH_NIGHT"'"}'
py get "$BODY" "$HDR" "t" >"$T/cash-after.txt" 2>/dev/null
if [ -s "$T/cash-before.txt" ] && cmp -s "$T/cash-before.txt" "$T/cash-after.txt"; then
  pass "[cash] the refused entries stored nothing: the ledger text is unchanged"
else
  fail "[cash] the refused entries stored nothing: the ledger text is unchanged" "the list of the night changed"
fi

CASH_COUNTED_TEXT=$(cents_text $((CASH_BASE + CASH_IN - CASH_OUT + 320)))
CASH_BAL3=$CASH_COUNTED_TEXT
tcall ca-count "$B" record_cash_count '{"total":'"$CASH_COUNTED_TEXT"',"note":"counted by B"}'
ck "[cash] record_cash_count with 3.20 more than the book: the difference +3.20 with its verdict and the correction booked" \
  "not x and re.match(r'Recorded count \d+\.\n$CASH_NIGHT count \d+: counted $CASH_COUNTED_TEXT \| book $CASH_BAL2 \| difference \+3\.20 \(within 10\.00: till change\) \| by $B_NAME \d{4}-\d\d-\d\d \d\d:\d\d \| difference booked as entry \d+ \| note: counted by B\nBooked the difference as correction entry \d+: in 3\.20; the book now follows the count\.\nBook balance now: $CASH_BAL3 EUR\.\n', t) is not None"
CASH_C1=$(val "re.match(r'Recorded count (\d+)\.', t).group(1)")
CASH_E3=$(val "re.search(r'correction entry (\d+):', t).group(1)")
tcall ca-bal1 "$A" get_cash_balance '{}'
ck "[cash] get_cash_balance now shows the count, its difference, the correction and the new balance" \
  "not x and t.startswith('Book balance now: $CASH_BAL3 EUR;') and 'Last count: count $CASH_C1 of $CASH_NIGHT, counted $CASH_COUNTED_TEXT EUR by $B_NAME ' in t and 'the book said $CASH_BAL2 before it; difference +3.20 EUR (within 10.00: till change). Booked as correction entry $CASH_E3.' in t"
tcall ca-cnt1 "$A" list_cash_counts '{"from_date":"'"$CASH_NIGHT"'","to_date":"'"$CASH_NIGHT"'"}'
ck "[cash] list_cash_counts lists the count with its difference and what moved since the count before" \
  "not x and t.startswith('1 count from $CASH_NIGHT to $CASH_NIGHT. Amounts in EUR.\n') and 'count $CASH_C1: counted $CASH_COUNTED_TEXT | book $CASH_BAL2 | difference +3.20 (within 10.00: till change) | by $B_NAME ' in t and re.search(r'difference booked as entry $CASH_E3 \| note: counted by B \| since (the start|count \d+): in 120\.50, out 45\.30 in 2 entries\n', t) is not None"
tcall ca-cntbad "$A" record_cash_count '{}'
ck "[cash] record_cash_count with nothing counted: 'give pieces, coins or total.'" "x and t.strip() == 'give pieces, coins or total.'"
tcall ca-cntmis "$A" record_cash_count '{"pieces":{"100":1},"total":50}'
ck "[cash] a total that does not match the pieces is refused and says what the pieces make" "x and t.strip() == 'total: 50.00 does not match the pieces and coins, which make 100.00.'"

tcall ca-void0 "$A" void_cash_entry '{"entry_id":'"$CASH_E2"',"reason":"wrong amount"}'
ck "[cash] voiding an entry that lies before a count is refused without before_count and changes nothing" \
  "x and t.startswith('Refused: entry $CASH_E2 lies before count $CASH_C1 of $CASH_NIGHT; voiding it changes that count') and t.rstrip().endswith('Nothing changed.')"
tcall ca-void "$A" void_cash_entry '{"entry_id":'"$CASH_E2"',"reason":"wrong amount","before_count":true}'
CASH_BAL4=$(cents_text $((CASH_BASE + CASH_IN + 320)))
ck "[cash] void_cash_entry with a reason: 'Voided entry N.', the VOIDED line with who and why, the changed count and the new balance" \
  "not x and t.startswith('Voided entry $CASH_E2.\n$CASH_NIGHT entry $CASH_E2: VOIDED, was out 45.30 | expense/supplies | Dostavchik Ltd | ') and ' | voided by $A_NAME ' in t and ': wrong amount | note: $CASH_NOTE_CYR\n' in t and 'Count $CASH_C1 of $CASH_NIGHT: difference now -42.10 ' in t and '; it was +3.20.' in t and 'Book balance now: $CASH_BAL4 EUR.\n' in t and t.rstrip().endswith('call add_cash_entry with replaces_entry_id $CASH_E2.')"
CASH_VOID_TIME=$(val "re.search(r'voided by \S+ (\d{4}-\d\d-\d\d \d\d:\d\d): wrong amount', t).group(1)")
tcall ca-void2 "$B" void_cash_entry '{"entry_id":'"$CASH_E2"',"reason":"again","before_count":true}'
ck "[cash] voiding the same entry again is refused: 'Refused: entry N is already voided (by ...: wrong amount); nothing changed.'" \
  "x and t.strip() == 'Refused: entry $CASH_E2 is already voided (by $A_NAME $CASH_VOID_TIME: wrong amount); nothing changed.'"
tcall ca-bal2 "$A" get_cash_balance '{}'
ck "[cash] the balance after the void is the balance before the entry plus the count's correction, and the second void changed nothing" "not x and t.startswith('Book balance now: $CASH_BAL4 EUR;')"
tcall ca-sum1 "$A" get_cash_summary '{"from_date":"'"$CASH_NIGHT"'","to_date":"'"$CASH_NIGHT"'"}'
ck "[cash] get_cash_summary of the night: balances, in and out by kind, the voided entry not counted, the count" \
  "not x and t.startswith('Cash ledger from $CASH_NIGHT to $CASH_NIGHT (1 night). Amounts in EUR.\nBook balance before $CASH_NIGHT: ') and 'after $CASH_NIGHT: $CASH_BAL4; ' in t and re.search(r'^in income/operations 120\.50 \(1 entry\)\n', t, re.M) is not None and re.search(r'^in correction/count_reconciliation 3\.20 \(1 entry\)\n', t, re.M) is not None and '1 voided entry not counted' in t and 'expense/supplies' not in t and re.search(r'^Counts: 1: ', t, re.M) is not None"
tcall ca-till "$A" book_till_cash '{"date":"'"$CASH_NIGHT"'"}'
ck "[cash] book_till_cash for a night without receipts: 'Nothing booked: night N has no POS receipts.' and not an error" \
  "not x and t.strip() == 'Nothing booked: night $CASH_NIGHT has no POS receipts.'"
tcall ca-till2 "$A" book_till_cash '{}'
ck "[cash] book_till_cash without a date: 'date: required.'" "x and t.strip() == 'date: required.'"
tcall ca-till3 "$A" get_cash_balance '{}'
ck "[cash] nothing was booked for the night without receipts: the balance is unchanged" "not x and t.startswith('Book balance now: $CASH_BAL4 EUR;')"
tcall ca-repl "$B" add_cash_entry '{"replaces_entry_id":'"$CASH_E2"',"amount":40,"before_count":true}'
ck "[cash] add_cash_entry with replaces_entry_id copies the voided entry and enters it again, recorded by the new caller" \
  "not x and t.startswith('Added entry ') and '; it replaces voided entry $CASH_E2.\n' in t and ': out 40.00 | expense/supplies | Dostavchik Ltd | ' in t and ' | replaces entry $CASH_E2 | note: $CASH_NOTE_CYR\n' in t and ' | by $B_NAME ' in t"

# --------------------------------------------------------------------------
# 10b. Notifications, bank and invoices (wave 3): every action once with valid arguments.
#      The writes touch only records this run creates: three invoice files with run-made
#      checksums, two payment requests to a run-made IBAN. No money moves: a payment request
#      is a record, and no outside system is configured in managed mode.
# --------------------------------------------------------------------------
W3_TODAY=$(py localday 0)
W3_DUE=$(py localday 20)
W3_IBAN=$(py iban "$RUN")
W3_SUPPLIER="Conformance Supplier $RUN"
w3_file() { # <n>: submit_invoice_file of file n of this run; prints the new invoice id
  tcall "w3-file$1" "$A" submit_invoice_file '{"drive_file_id":"conf-'"$RUN"'-'"$1"'","path":"Conformance/'"$RUN"'/file-'"$1"'.pdf","md5":"'"$(py md5 "conformance $RUN $1")"'","size_bytes":2048,"mime_type":"application/pdf","modified_utc_s":'"$RUN"'}'
}
tcall w3-nlist "$A" list_notifications '{"status":"all"}'
ck "[notifications] list: all notifications, a count first" "not x and re.match(r'(No|\d+) ', t) is not None"
W3_NOTES=$(val "int(re.match(r'(\d+) ', t).group(1)) if re.match(r'\d+ ', t) else 0")
W3_NO_NOTE=$(( ${W3_NOTES:-0} + 1 ))
tcall w3-ndone "$A" mark_notification_done '{"notification_id":'"$W3_NO_NOTE"',"note":"conformance run '"$RUN"'"}'
ck "[notifications] mark_done of a notification that does not exist (none can be raised within a run) names it and writes nothing" \
  "x and t.strip() == 'notification_id: no notification $W3_NO_NOTE.'"
tcall w3-card "$A" get_card_income '{}'
ck "[bank] card_income: the last nights, read only" "not x and len(t) > 0"
tcall w3-wallet "$A" get_wallet '{}'
ck "[bank] wallet: balances and beneficiaries as last read, read only" "not x and len(t) > 0"
w3_file 1
ck "[invoices] submit_file: a new file gets an invoice id and waits to be read" "not x and re.match(r'Added invoice \d+: waiting to be read\.\n', t) is not None"
W3_INV1=$(val "re.match(r'Added invoice (\d+):', t).group(1)")
w3_file 1
ck "[invoices] submit_file again with the same checksum adds nothing and names the invoice" "not x and t.startswith('Already known: invoice ${W3_INV1:-0}')"
tcall w3-waiting "$A" list_invoice_files_to_read '{}'
ck "[invoices] list_files: the new file waits to be read" "not x and 'Conformance/$RUN/file-1.pdf' in t"
tcall w3-read "$A" submit_invoice_reading '{"invoice_id":'"${W3_INV1:-0}"',"outcome":"read","supplier_name":"'"$W3_SUPPLIER"'","iban":"'"$W3_IBAN"'","invoice_number":"CONF-'"$RUN"'","issue_date":"'"$W3_TODAY"'","gross":12.34,"currency":"EUR","payment_method":"bank_transfer","extractors":"local"}'
ck "[invoices] submit_reading: the fields are recorded" "not x and t.startswith('Recorded the reading of invoice ${W3_INV1:-0}')"
tcall w3-correct "$A" correct_invoice '{"invoice_id":'"${W3_INV1:-0}"',"invoice_number":"CONF-'"$RUN"'-A"}'
ck "[invoices] correct: a person's correction is recorded" "not x and t.startswith('Corrected invoice ${W3_INV1:-0}')"
tcall w3-get "$A" get_invoice '{"invoice_id":'"${W3_INV1:-0}"'}'
ck "[invoices] get: the invoice shows the corrected number and the IBAN" "not x and 'CONF-$RUN-A' in t and '$W3_IBAN' in t"
tcall w3-list "$A" list_invoices '{"supplier":"'"$W3_SUPPLIER"'"}'
ck "[invoices] list: the unpaid invoice of the run's supplier is listed" "not x and 'CONF-$RUN-A' in t"
tcall w3-req "$A" request_payment '{"iban":"'"$W3_IBAN"'","amount":12.34,"reason":"Conformance '"$RUN"'","due_date":"'"$W3_DUE"'","invoice_ids":['"${W3_INV1:-0}"']}'
ck "[bank] request_payment: a request for the run's invoice, not paid, with what to enter in the app" "not x and re.match(r'Requested payment \d+; not paid yet\.', t) is not None"
W3_REQ1=$(val "re.match(r'Requested payment (\d+);', t).group(1)")
tcall w3-reqs "$A" list_payment_requests '{"request_id":'"${W3_REQ1:-0}"'}'
ck "[bank] list_requests: the request in detail" "not x and '$W3_IBAN' in t"
tcall w3-paid "$A" mark_payment_paid '{"request_id":'"${W3_REQ1:-0}"'}'
ck "[bank] mark_paid: the run's request is recorded as paid" "not x and t.startswith('Marked request ${W3_REQ1:-0}')"
tcall w3-req2 "$A" request_payment '{"iban":"'"$W3_IBAN"'","amount":1.5,"reason":"Conformance '"$RUN"' second","due_date":"'"$W3_DUE"'"}'
W3_REQ2=$(val "re.match(r'Requested payment (\d+);', t).group(1)")
tcall w3-cancel "$A" cancel_payment_request '{"request_id":'"${W3_REQ2:-0}"'}'
ck "[bank] cancel_request: the run's second request is cancelled" "not x and t.startswith('Cancelled request ${W3_REQ2:-0}')"
w3_file 2
W3_INV2=$(val "re.match(r'Added invoice (\d+):', t).group(1)")
tcall w3-read2 "$A" submit_invoice_reading '{"invoice_id":'"${W3_INV2:-0}"',"outcome":"read","supplier_name":"'"$W3_SUPPLIER"'","invoice_number":"CONF-'"$RUN"'-B","issue_date":"'"$W3_TODAY"'","gross":3.2,"currency":"EUR","payment_method":"card"}'
tcall w3-link "$A" link_invoice_payment '{"invoice_id":'"${W3_INV2:-0}"',"paid_elsewhere":"conformance run"}'
ck "[invoices] link_payment: the run's second file is marked paid elsewhere" "not x and t.startswith('Marked invoice ${W3_INV2:-0}')"
tcall w3-unlink "$A" unlink_invoice_payment '{"invoice_id":'"${W3_INV2:-0}"'}'
ck "[invoices] unlink_payment: the link is removed" "not x and t.startswith('Unlinked invoice ${W3_INV2:-0}')"
w3_file 3
W3_INV3=$(val "re.match(r'Added invoice (\d+):', t).group(1)")
tcall w3-notinv "$A" mark_not_an_invoice '{"invoice_id":'"${W3_INV3:-0}"',"reason":"conformance run, a delivery note"}'
ck "[invoices] mark_not_invoice: the run's third file is not an invoice" "not x and t.startswith('Marked invoice ${W3_INV3:-0}')"

# --------------------------------------------------------------------------
# 11. Bad arguments, an oversized argument, an unknown tool.
# --------------------------------------------------------------------------
tcall ar-unknown "$A" no_such_tool_exists '{}'
if [ "$STATUS" = 200 ] || [ "$STATUS" = 400 ] || [ "$STATUS" = 404 ]; then
  expect "[arguments] an unknown tool name is a JSON-RPC error -32602 'Unknown tool'" "isobj(e) and e.get('code') == -32602 and 'nknown tool' in e.get('message', '')"
else
  fail "[arguments] an unknown tool name is a JSON-RPC error -32602 'Unknown tool'" "HTTP $STATUS"
fi
tcall ar-unknown-anon - no_such_tool_exists '{}'
expect "[arguments] an unknown tool without a caller is the same protocol error" "isobj(e) and e.get('code') == -32602"
tcall ar-key "$A" request_feature '{"title":"x","colour":"red"}'
ck "[arguments] an unknown argument is a tool error that names it" "x and 'unknown argument colour' in t"
tcall ar-type "$A" request_feature '{"title":42}'
ck "[arguments] an argument of the wrong type is a tool error that names it" "x and t.startswith('title ')"
tcall ar-ctl "$A" request_feature '{"title":"two\nlines"}'
ck "[arguments] a title with a line break is a tool error that names the argument" "x and t.startswith('title must be one line')"
tcall ar-title "$A" request_feature '{"title":"'"$(printf 't%.0s' $(seq 1 161))"'"}'
ck "[arguments] a title of 161 bytes is a tool error that names the argument and the 160-byte limit" \
  "x and t.startswith('title is too long: 161 bytes, the limit is 160 bytes')"
tcall ar-big "$A" request_feature '{"title":"'"$(head -c 30000 /dev/zero | tr '\0' 'q')"'"}'
ck "[arguments] a title of 30,000 bytes is a tool error that names the argument, not a crash" "x and t.startswith('title is too long: 30000 bytes')"
head -c 70000 /dev/zero | tr '\0' 'q' >"$T/big-title.txt"
printf '{"jsonrpc":"2.0","id":61,"method":"tools/call","params":{"name":"feedback","arguments":{"action":"request","title":"%s"}}}' "$(cat "$T/big-title.txt")" >"$T/big-call.json"
post ar-huge "@$T/big-call.json" -H "MCP-Protocol-Version: $NEGOTIATED" -H "Cf-Access-Jwt-Assertion: $(mktoken "$A")" -H 'Expect:'
if [ "$STATUS" = 413 ] || [ "$STATUS" = 400 ]; then
  pass "[arguments] a request body of 70,000 bytes is refused with $STATUS (the cap is 65,536 bytes)"
else
  fail "[arguments] a request body of 70,000 bytes is refused with 413" "HTTP $STATUS"
fi
tcall ar-after "$A" list_requests '{}'
ck "[arguments] none of the refused requests was stored, and the server still answers" \
  "not x and 'qqqq' not in t and 'colour' not in t and 'tttttttttt' not in t"

# --------------------------------------------------------------------------
# 12. The enforce mode (a second instance; ACCESS_MODE is left out of its file,
#     so this also checks that the default is enforce). The key fetch to the
#     invented issuer fails, so no key is ever loaded.
# --------------------------------------------------------------------------
if [ "$MANAGED" = 1 ]; then
  ENF_PORT=$(py freeport)
  ENF_URL=http://127.0.0.1:$ENF_PORT/mcp
  write_credentials "$T/cred-enforce.env" "ACCESS_ISSUER=$ISSUER" "ACCESS_AUDIENCE=$AUDIENCE"
  mkdir -p "$T/data-enforce"
  start_server "$T/data-enforce" "$ENF_PORT" "$T/cred-enforce.env" "$T/enforce.log"
  ENFORCE_PID=$LAST_PID
  if wait_ready "$ENF_URL" "$ENFORCE_PID"; then
    SAVED_URL=$URL
    URL=$ENF_URL
    tcall en-none - list_people '{}'
    ck "[enforce] a tool call without the header: 'Refused: no signed-in caller.'" "x and t.startswith('Refused: no signed-in caller.')"
    tcall en-unsigned "$A" list_people '{}'
    ck "[enforce] a token that cannot be checked (no keys): 'Refused: the server cannot check sign-ins right now. Try again in a minute.'" \
      "x and t == 'Refused: the server cannot check sign-ins right now. Try again in a minute.'"
    tcall en-forged "raw:garbage" list_people '{}'
    if [ "$STATUS" = 403 ] && [ ! -s "$BODY" ]; then
      pass "[enforce] a malformed token on tools/call: 403 with no body"
    else
      fail "[enforce] a malformed token on tools/call: 403 with no body" "HTTP $STATUS, $(wc -c <"$BODY") body bytes"
    fi
    list_any en-list -H 'Cf-Access-Jwt-Assertion: garbage'
    if [ "$STATUS" = 403 ] && [ ! -s "$BODY" ]; then
      pass "[enforce] a malformed token on tools/list: 403 with no body"
    else
      fail "[enforce] a malformed token on tools/list: 403 with no body" "HTTP $STATUS"
    fi
    list_any en-list2
    if [ "$STATUS" = 200 ]; then
      expect "[enforce] tools/list without a token is served" "isobj(r) and len(r.get('tools', [])) == len(FAMILIES)"
    else
      fail "[enforce] tools/list without a token is served" "HTTP $STATUS"
    fi
    URL=$SAVED_URL
  else
    fail "[enforce] second instance without ACCESS_MODE starts" "log: $(head -c 300 "$T/enforce.log")"
  fi
  [ -z "$ENFORCE_PID" ] || { stop_server "$ENFORCE_PID" TERM; ENFORCE_PID=; }
else
  skip "[enforce] default mode and enforce-mode answers" "needs CLUBD_BIN (a second instance without ACCESS_MODE)"
fi

# --------------------------------------------------------------------------
# 13. clubd import hands a calendar command file to the running service.
#     The file holds six 96-byte command records (brand, series, event, name,
#     slug, event series) in the layout of systems/club/calendar/cal/README.md.
# --------------------------------------------------------------------------
EVENT_ID=00000000-0000-0000-0000-0000c0f0e001
SERIES_ID=00000000-0000-0000-0000-0000c0f05e51
SERIES_NAME="Conformance Series"
EVENT_NAME="Conformance Night"
IMPORTED=0
if [ "$MANAGED" = 1 ]; then
  EVENT_DATE=$(py mkimport "$DATA/conformance-cal.import" Testclub "$EVENT_NAME" "$SERIES_NAME")
  OUT=$(timeout 60 "$CLUBD_BIN" import --dir "$DATA" conformance-cal.import 2>"$T/import.err")
  RC=$?
  if [ "$RC" = 0 ] && [ "$OUT" = 'imported: commands 6, facts appended 6, rejected 0' ]; then
    pass "[import] clubd import through the running service prints 'imported: commands 6, facts appended 6, rejected 0'"
    IMPORTED=1
  else
    fail "[import] clubd import through the running service prints its result line" "exit $RC, stdout '$OUT', stderr '$(head -c 200 "$T/import.err")'"
  fi
  OUT=$(timeout 60 "$CLUBD_BIN" import --dir "$DATA" conformance-cal.import 2>"$T/import.err")
  RC=$?
  if [ "$RC" = 0 ] && [ "$OUT" = 'imported: commands 6, facts appended 0, rejected 0' ]; then
    pass "[import] importing the same file again appends nothing"
  else
    fail "[import] importing the same file again appends nothing" "exit $RC, stdout '$OUT'"
  fi
  py mkbadimport "$DATA/conformance-short.import" short
  OUT=$(timeout 60 "$CLUBD_BIN" import --dir "$DATA" conformance-short.import 2>&1 >/dev/null)
  RC=$?
  if [ "$RC" = 1 ] && printf '%s\n' "$OUT" | grep -Eq '^clubd: import stopped: .* after commands 0, facts appended 0, rejected 0$'; then
    pass "[import] a file that is not whole 96-byte records stops with a line on standard error, exit 1"
  else
    fail "[import] a file that is not whole 96-byte records stops with a line on standard error, exit 1" "exit $RC, '$OUT'"
  fi
  py mkbadimport "$DATA/conformance-fact.import" fact
  OUT=$(timeout 60 "$CLUBD_BIN" import --dir "$DATA" conformance-fact.import 2>&1 >/dev/null)
  RC=$?
  if [ "$RC" = 1 ] && printf '%s\n' "$OUT" | grep -Eq '^clubd: import stopped: .* after commands 0, facts appended 0, rejected 0$'; then
    pass "[import] a file with a fact record (not a command) is refused as a whole, exit 1"
  else
    fail "[import] a file with a fact record (not a command) is refused as a whole, exit 1" "exit $RC, '$OUT'"
  fi
  OUT=$(timeout 60 "$CLUBD_BIN" import --dir "$DATA" no-such-file.import 2>&1 >/dev/null)
  RC=$?
  if [ "$RC" = 1 ] && printf '%s\n' "$OUT" | grep -Eq '^clubd: import stopped: '; then
    pass "[import] a file that does not exist stops with 'clubd: import stopped: ...', exit 1"
  else
    fail "[import] a file that does not exist stops with 'clubd: import stopped: ...', exit 1" "exit $RC, '$OUT'"
  fi
  OUT=$(timeout 60 "$CLUBD_BIN" import --dir "$DATA" ../escape.import 2>&1 >/dev/null)
  RC=$?
  if [ "$RC" = 1 ] && printf '%s\n' "$OUT" | grep -Eq '^clubd: import stopped: '; then
    pass "[import] a file name with a directory part is refused, exit 1"
  else
    fail "[import] a file name with a directory part is refused, exit 1" "exit $RC, '$OUT'"
  fi
else
  skip "[import] clubd import prints its result line" "needs CLUBD_BIN and its data directory"
fi

if [ "$IMPORTED" = 1 ]; then
  tcall im-up "$A" list_upcoming_events '{}'
  ck "[import] list_upcoming_events shows the imported event with its brand, kind and link" \
    "not x and json.loads(t)['count'] == 1 and json.loads(t)['events'][0]['name'] == '$EVENT_NAME' and json.loads(t)['events'][0]['brand'] == 'Testclub' and json.loads(t)['events'][0]['kind'] == 'party' and json.loads(t)['events'][0]['url'] == 'https://club.example.com/e/conformance-night'"
  tcall im-find "$A" find_events '{"date":"'"$EVENT_DATE"'"}'
  ck "[import] find_events on its night: one line with the local time, series, status and id" \
    "not x and t.startswith('1 event on the night of $EVENT_DATE (local time).\n') and re.search(r'^$EVENT_DATE 2[23]:00-0[67]:00 $EVENT_NAME \| series: $SERIES_NAME \($SERIES_ID\) \| status: published \| id: $EVENT_ID\n', t, re.M) is not None"
  tcall im-series "$A" list_series '{}'
  ck "[import] list_series shows the series with its upcoming count and id" \
    "not x and re.search(r'^$SERIES_NAME \| upcoming: 1 \| id: $SERIES_ID\n', t, re.M) is not None"
  tcall im-find-s "$A" find_events '{"from_date":"'"$EVENT_DATE"'","to_date":"'"$EVENT_DATE"'","series_id":"'"$SERIES_NAME"'"}'
  ck "[import] find_events by series name finds the event" "not x and t.startswith('1 event on the night')"
  tcall im-find-n "$A" find_events '{"date":"'"$EVENT_DATE"'","brand":"no such brand"}'
  ck "[import] find_events with an unknown brand: 'unknown brand'" "x and t == 'unknown brand'"
else
  skip "[import] the imported event is visible through the calendar tools" "no import in this run"
fi

# --------------------------------------------------------------------------
# 14. Shifts and reservations on the imported event: two callers, each sees their own.
# --------------------------------------------------------------------------
if [ "$IMPORTED" = 1 ]; then
  tcall cs-def "$A" set_default_shifts '{"series_id":"'"$SERIES_ID"'","shifts":[{"position":"'"$POSITION"'","count":2,"start_offset_min":-30,"end_offset_min":30}]}'
  ck "[shifts] set_default_shifts for the imported series: 'Set the default shifts of ...' and the planned event follows it" \
    "not x and t.startswith('Set the default shifts of $SERIES_NAME (series $SERIES_ID).\n') and re.search(r'  $POSITION x2 \| start -30 \| end \+30 \| EUR 16\.00', t) and t.rstrip().endswith('1 planned event of this series follows it.')"
  tcall cs-defs "$B" list_default_shifts '{}'
  ck "[shifts] list_default_shifts shows the set: 1 line, 2 shifts" \
    "not x and re.search(r'^$SERIES_NAME \| series $SERIES_ID \| 1 line, 2 shifts \| since \d{4}-\d{2}-\d{2}\n', t, re.M) is not None"
  tcall cs-list "$A" list_shifts '{"event_id":"'"$EVENT_ID"'"}'
  ck "[shifts] list_shifts of the event: both shifts open, local times, pay" \
    "not x and t.startswith('1 event, 2 shifts, 2 open.\n') and re.search(r'  $POSITION 1 \| 2[12]:30-0[67]:30 \| OPEN \| EUR 16\.00\n', t) is not None"
  tcall cs-as-a "$A" assign_shift '{"event_id":"'"$EVENT_ID"'","position":"'"$POSITION"'","person":"'"$A"'","note":"opens the bar"}'
  ck "[shifts] assign_shift by email, with a note: 'Assigned A (#n) to X 1.' and 'Note set.'" \
    "not x and t.startswith('Assigned $A_NAME (#$A_ID) to $POSITION 1.\nNote set.\n') and 'note: opens the bar' in t"
  tcall cs-as-b "$A" assign_shift '{"date":"'"$EVENT_DATE"'","position":"'"$POSITION"'","person":'"$B_ID"'}'
  ck "[shifts] assign_shift by night and person id: B gets slot 2" "not x and t.startswith('Assigned $B_NAME (#$B_ID) to $POSITION 2.\n')"
  tcall cs-my-a "$A" my_shifts '{}'
  ck "[callers] my_shifts for A lists A's shift (slot 1, note) and not B's" \
    "not x and t.startswith('1 upcoming shift for $A_NAME (#$A_ID).\n') and '| $POSITION 1 |' in t and 'note: opens the bar' in t and '$POSITION 2' not in t"
  tcall cs-my-b "$B" my_shifts '{}'
  ck "[callers] my_shifts for B lists B's shift (slot 2) and not A's" \
    "not x and t.startswith('1 upcoming shift for $B_NAME (#$B_ID).\n') and '| $POSITION 2 |' in t and '$POSITION 1' not in t and 'opens the bar' not in t"
  tcall cs-my-c "$C" my_shifts '{}'
  ck "[callers] my_shifts for C, who has none: '0 upcoming shifts for C (#n).'" "not x and re.match(r'0 upcoming shifts for $C_NAME \(#\d+\)\.', t) is not None"
  tcall cs-un "$A" unassign_shift '{"event_id":"'"$EVENT_ID"'","person":'"$B_ID"'}'
  ck "[shifts] unassign_shift: 'Unassigned B (#n) from X 2.' and the shift is OPEN again" \
    "not x and t.startswith('Unassigned $B_NAME (#$B_ID) from $POSITION 2.\n') and re.search(r'  $POSITION 2 \| .* \| OPEN \|', t) is not None"
  tcall cs-my-b2 "$B" my_shifts '{}'
  ck "[callers] after the unassign B has no shifts and A still has one" "not x and t.startswith('0 upcoming shifts for $B_NAME')"
  tcall cs-add "$A" add_shift '{"event_id":"'"$EVENT_ID"'","position":"'"$POSITION"'"}'
  ck "[shifts] add_shift adds slot 3 marked added: 'Added X 3.'" "not x and t.startswith('Added $POSITION 3.\n') and re.search(r'  $POSITION 3 \| .* \| added', t) is not None"
  tcall cs-rm "$A" remove_shift '{"event_id":"'"$EVENT_ID"'","position":"'"$POSITION"'"}'
  ck "[shifts] remove_shift removes the highest open slot: 'Removed X 3.'" "not x and t.startswith('Removed $POSITION 3.\n')"
  tcall cs-ghost "$A" assign_shift '{"event_id":"'"$EVENT_ID"'","position":"'"$POSITION"'","person":4000000000}'
  ck "[shifts] assign_shift to a person who does not exist: 'Refused: person #N is unknown or not active.'" \
    "x and t.startswith('Refused: person #4000000000 is unknown or not active.')"
  tcall cs-nopos "$A" assign_shift '{"event_id":"'"$EVENT_ID"'","position":"No such position","person":'"$A_ID"'}'
  ck "[shifts] assign_shift of a position that does not exist is a tool error that names it" "x and t.startswith('unknown position No such position')"

  tcall cr-book "$A" book_reservation '{"event_id":"'"$EVENT_ID"'","table":"B3","party_size":4,"arrival":"22:00","guest_name":"Guest '$RUN'","notes":"Birthday"}'
  ck "[reservations] book_reservation: 'Requested; not yet on the website.' and the record, marked change waiting" \
    "not x and t.startswith('Requested; not yet on the website.\nReservation ') and ': change waiting.\n' in t and 'table: B3\nparty: 4\narrival: 22:00 local\nstatus: active\nname: Guest $RUN\n' in t and 'notes: Birthday' in t"
  RESV_ID=$(val "re.search(r'Reservation ([0-9a-f-]{36}):', t).group(1)")
  tcall cr-hist "$B" get_reservation '{"reservation_id":"'"$RESV_ID"'"}'
  ck "[reservations] get_reservation by another caller shows the history with the booker's name" \
    "not x and re.search(r'history: 1 change\nchange \d+ \| \d{4}-\d{2}-\d{2} \d{2}:\d{2} \| $A_NAME \| book \| waiting', t) is not None and 'starts $EVENT_DATE 2' in t"
  tcall cr-list "$B" list_reservations '{"date":"'"$EVENT_DATE"'"}'
  ck "[reservations] list_reservations by night: the line with table, party, guest and mark" \
    "not x and t.startswith('1 reservation on $EVENT_DATE in 1 event') and re.search(r'^$RESV_ID \| 22:00 \| table B3 \| party 4 \| Guest $RUN \| active \| change waiting\n', t, re.M) is not None"
  tcall cr-taken "$B" book_reservation '{"event_id":"'"$EVENT_ID"'","table":"B3","party_size":2,"arrival":"22:30","guest_name":"Late"}'
  ck "[reservations] a table that is taken: 'Refused: table B3 is taken at this event.'" "x and t.startswith('Refused: table B3 is taken at this event.')"
  tcall cr-party "$A" book_reservation '{"event_id":"'"$EVENT_ID"'","table":"B5","party_size":9,"arrival":"22:00","guest_name":"Big"}'
  ck "[reservations] a party of 9: 'Refused: party size must be 2 to 6.'" "x and t.strip() == 'Refused: party size must be 2 to 6.'"
  tcall cr-arrival "$A" book_reservation '{"event_id":"'"$EVENT_ID"'","table":"B5","party_size":4,"arrival":"25:00","guest_name":"Late"}'
  ck "[reservations] an arrival of 25:00: 'Refused: arrival must be between 00:00 and 23:59.'" "x and t.strip() == 'Refused: arrival must be between 00:00 and 23:59.'"
  tcall cr-upd "$A" update_reservation '{"reservation_id":"'"$RESV_ID"'","table":"B4"}'
  ck "[reservations] update_reservation: 'Requested; ...' and the record shows the new table and 2 changes" \
    "not x and t.startswith('Requested; not yet on the website.\n') and 'table: B4\n' in t and 'history: 2 changes\n' in t"
  tcall cr-cancel0 "$A" cancel_reservation '{"reservation_id":"'"$RESV_ID"'"}'
  ck "[reservations] cancel_reservation without a reason is a tool error that names it" "x and t.startswith('reason: ')"
  tcall cr-cancel "$A" cancel_reservation '{"reservation_id":"'"$RESV_ID"'","reason":"guest called"}'
  ck "[reservations] cancel_reservation: the record says cancelled with the reason" \
    "not x and t.startswith('Requested; not yet on the website.\n') and 'status: cancelled\n' in t and re.search(r'cancelled: \d{4}-\d{2}-\d{2} \d{2}:\d{2} \(guest called\)\n', t) is not None"
  tcall cr-reinst "$A" reinstate_reservation '{"reservation_id":"'"$RESV_ID"'"}'
  ck "[reservations] reinstate_reservation: active again, 4 changes in the history" "not x and 'status: active\n' in t and 'history: 4 changes\n' in t"
  tcall cr-none "$A" get_night_income '{"event_id":"'"$EVENT_ID"'"}'
  ck "[money] get_night_income by event id names the event and the night" \
    "not x and re.match(r'Night $EVENT_DATE \(\w+day\): not started; ', t) is not None and 'Events: $EVENT_NAME (event $EVENT_ID).' in t"
else
  skip "[shifts] shift flow, per-caller shifts and reservations on an imported event" "no calendar data: needs the import (CLUBD_BIN)"
fi

# --------------------------------------------------------------------------
# 15. A quiet server: with nothing to do and no outside system configured,
#     the timer and the adapters append nothing and print nothing but access lines.
# --------------------------------------------------------------------------
if [ "$MANAGED" = 1 ]; then
  SIZE1=$(stat -c %s "$DATA/club.dlog" 2>/dev/null)
  LINES1=$(wc -l <"$SERVER_LOG")
  sleep 4
  SIZE2=$(stat -c %s "$DATA/club.dlog" 2>/dev/null)
  if [ -n "$SIZE1" ] && [ "$SIZE1" = "$SIZE2" ]; then
    pass "[idle] four idle seconds (ticks, adapters not configured) append nothing to the event log"
  else
    fail "[idle] four idle seconds append nothing to the event log" "club.dlog was ${SIZE1:-missing} bytes, then ${SIZE2:-missing}"
  fi
  ODD=$(grep -Ev '^(serving |clubd: access )' "$SERVER_LOG" | head -3)
  if [ -z "$ODD" ]; then
    pass "[idle] the server's own output holds only the serving line and access lines"
  else
    fail "[idle] the server's own output holds only the serving line and access lines" "$ODD"
  fi
  LEAK=
  for needle in "@example.com" "conf-" "eyJ" "${ISSUER#https://}" "$AUDIENCE" "SECRET" "not-a-real-signature"; do
    if grep -Fq -- "$needle" "$SERVER_LOG"; then
      LEAK="$LEAK $needle"
    fi
  done
  if [ -z "$LEAK" ]; then
    pass "[idle] the log never holds a caller's email, a token, the issuer or the audience"
  else
    fail "[idle] the log never holds a caller's email, a token, the issuer or the audience" "found:$LEAK"
  fi
else
  skip "[idle] a quiet server appends nothing; the log holds no secrets" "needs CLUBD_BIN (the log file and the data directory)"
fi

# --------------------------------------------------------------------------
# 16. Replay: after a restart (SIGTERM) and after SIGKILL the same reads give the same text.
# --------------------------------------------------------------------------
snapshot() { # <dir>: the reads whose text must survive a restart
  local dir=$T/$1 n=0 line
  mkdir -p "$dir"
  while IFS='|' read -r who tool args; do
    [ -n "$who" ] || continue
    n=$((n + 1))
    case $who in
      A) who=$A ;;
      B) who=$B ;;
    esac
    tcall snap "$who" "$tool" "$args"
    py get "$BODY" "$HDR" "t" >"$dir/$n.txt" 2>/dev/null
    py stable "$dir/$n.txt" >"$dir/$n.s" 2>/dev/null
  done <<LIST
A|list_requests|{}
B|get_request|{"id":"$FB_ID"}
B|get_request|{"id":"$BUG_ID"}
A|list_people|{"include_removed":true}
A|get_night_income|{"date":"$FDATE"}
A|list_income|{"from_date":"$FDATE","to_date":"$FDATE2"}
A|list_positions|{}
A|list_default_shifts|{}
A|my_shifts|{}
B|my_shifts|{}
A|list_shifts|{"from_date":"$(date -u +%F)","to_date":"$(date -u -d '+6 days' +%F)"}
A|list_series|{}
A|list_upcoming_events|{}
A|find_events|{"date":"${EVENT_DATE:-2090-01-01}"}
A|list_reservations|{"date":"${EVENT_DATE:-2090-01-01}"}
A|get_reservation|{"reservation_id":"${RESV_ID:-$RESV_GHOST}"}
A|list_products|{}
A|get_product_change|{}
A|list_cash_ledger|{"from_date":"$CASH_NIGHT","to_date":"$CASH_NIGHT"}
B|get_cash_balance|{}
A|get_cash_summary|{"from_date":"$CASH_NIGHT","to_date":"$CASH_NIGHT"}
A|list_cash_counts|{"from_date":"$CASH_NIGHT","to_date":"$CASH_NIGHT"}
LIST
  printf '%s\n' "$n" >"$dir/count"
}

compare_snapshots() { # <label> <dir a> <dir b>
  local n i bad=
  n=$(cat "$T/$2/count")
  for i in $(seq 1 "$n"); do
    if ! cmp -s "$T/$2/$i.s" "$T/$3/$i.s"; then
      bad="$bad #$i"
    fi
  done
  if [ -z "$bad" ] && [ "$n" -gt 0 ] && [ -s "$T/$2/1.s" ]; then
    pass "$1 ($n reads give the same text)"
  else
    fail "$1" "reads that changed:${bad:- none changed, but the snapshot is empty}"
    for i in $bad; do
      diff "$T/$2/${i#\#}.s" "$T/$3/${i#\#}.s" | head -6 | sed 's/^/        /'
      break
    done
  fi
}

if [ "$MANAGED" = 1 ]; then
  snapshot before
  stop_server "$SERVER_PID" TERM
  SERVER_PID=
  if ! curl -s -o /dev/null --max-time 2 "$URL" 2>/dev/null; then
    pass "[restart] SIGTERM stops the service (nothing answers any more)"
  else
    fail "[restart] SIGTERM stops the service" "something still answers on $URL"
  fi
  cp "$SERVER_LOG" "$T/clubd-first.log"
  start_server "$DATA" "$PORT" "$CRED_OK" "$SERVER_LOG"
  SERVER_PID=$LAST_PID
  if wait_ready "$URL" "$SERVER_PID"; then
    REPLAYED=$(sed -n 's/^serving http:.*events replayed \([0-9][0-9]*\), torn bytes cut \([0-9][0-9]*\)$/\1 \2/p' "$SERVER_LOG" | head -1)
    case $REPLAYED in
      "") fail "[restart] the restarted service says how many events it replayed" "no serving line: $(head -c 200 "$SERVER_LOG")" ;;
      0\ *) fail "[restart] the restarted service replays the log" "events replayed 0 after $FB_ID, the people and the import were written" ;;
      *\ 0) pass "[restart] the restarted service replays ${REPLAYED% *} events and cuts no torn bytes" ;;
      *) fail "[restart] the restarted service cuts no torn bytes" "serving line says: $REPLAYED (events, torn bytes)" ;;
    esac
    snapshot after1
    compare_snapshots "[restart] after a restart every read gives the same text" before after1
    tcall rs-new "$A" request_feature '{"title":"After restart '"$RUN"'"}'
    NEW_ID=$(val "re.match(r'Added (R-\d+)\.', t).group(1)")
    BUG_N=${BUG_ID#R-}
    if [ -n "$NEW_ID" ] && [ "${NEW_ID#R-}" -gt "$BUG_N" ]; then
      pass "[restart] request ids carry on after the restart ($BUG_ID before, $NEW_ID after)"
    else
      fail "[restart] request ids carry on after the restart" "$BUG_ID before, '$NEW_ID' after"
    fi
    tcall rs-comment "$B" comment_on_request '{"id":"'"$FB_ID"'","text":"Written just before the kill"}'
    ck "[restart] a write after the restart is accepted" "not x and t.startswith('Comment added to $FB_ID.')"
    snapshot after2
    stop_server "$SERVER_PID" KILL
    SERVER_PID=
    start_server "$DATA" "$PORT" "$CRED_OK" "$SERVER_LOG"
    SERVER_PID=$LAST_PID
    if wait_ready "$URL" "$SERVER_PID"; then
      snapshot after3
      compare_snapshots "[restart] after SIGKILL the acknowledged writes are all there: every read gives the same text" after2 after3
      tcall rs-kill "$A" get_request '{"id":"'"$FB_ID"'"}'
      ck "[restart] the comment acknowledged just before SIGKILL is in the replayed request" "not x and 'Written just before the kill' in t"
      tcall rs-sync "$A" get_sync_status '{}'
      ck "[restart] after the restart the point-of-sale adapter still says not configured" "not x and 'not configured' in t"
      tcall rs-people "$A" list_people '{}'
      ck "[restart] the callers are still known after the restart (no duplicate people)" \
        "not x and len(re.findall(r'^person \d+: $A_NAME;', t, re.M)) == 1 and len(re.findall(r'^person \d+: $B_NAME;', t, re.M)) == 1"
    else
      fail "[restart] the service starts again after SIGKILL" "log: $(head -c 300 "$SERVER_LOG")"
    fi
  else
    fail "[restart] the service starts again on the same data directory" "log: $(head -c 300 "$SERVER_LOG")"
  fi

  # A torn tail (a record cut short by a crash) is cut at start-up and counted; a damaged
  # record in the middle refuses the start and leaves the file alone. Both on copies.
  TORN_PORT=$(py freeport)
  rm -rf "$T/data-clean" "$T/data-torn" "$T/data-bad"
  cp -r "$DATA" "$T/data-clean"
  cp -r "$DATA" "$T/data-torn"
  cp -r "$DATA" "$T/data-bad"
  start_server "$T/data-clean" "$TORN_PORT" "$CRED_OK" "$T/clean.log"
  CLEAN_PID=$LAST_PID
  wait_ready "http://127.0.0.1:$TORN_PORT/mcp" "$CLEAN_PID"
  CLEAN_LINE=$(sed -n 's/^serving http:.*\(events replayed [0-9]*\), torn bytes cut 0$/\1/p' "$T/clean.log" | head -1)
  stop_server "$CLEAN_PID" TERM
  head -c 50 /dev/urandom >>"$T/data-torn/club.dlog"
  SIZE_TORN=$(stat -c %s "$T/data-torn/club.dlog")
  start_server "$T/data-torn" "$TORN_PORT" "$CRED_OK" "$T/torn.log"
  TORN_PID=$LAST_PID
  if wait_ready "http://127.0.0.1:$TORN_PORT/mcp" "$TORN_PID"; then
    TORN_LINE=$(sed -n 's/^serving http:.*\(events replayed [0-9]*\), torn bytes cut 50$/\1/p' "$T/torn.log" | head -1)
    if [ -n "$TORN_LINE" ] && [ "$TORN_LINE" = "$CLEAN_LINE" ] && [ "$(stat -c %s "$T/data-torn/club.dlog")" = "$((SIZE_TORN - 50))" ]; then
      pass "[restart] 50 torn bytes at the end of the log are cut ('torn bytes cut 50') and every event is still replayed"
    else
      fail "[restart] 50 torn bytes at the end of the log are cut and every event is still replayed" "clean: '$CLEAN_LINE'; torn: $(grep '^serving' "$T/torn.log")"
    fi
    SAVED_URL=$URL
    URL=http://127.0.0.1:$TORN_PORT/mcp
    tcall to-get "$B" get_request '{"id":"'"$FB_ID"'"}'
    URL=$SAVED_URL
    py get "$BODY" "$HDR" "t" >"$T/torn-get.txt" 2>/dev/null
    tcall to-main "$B" get_request '{"id":"'"$FB_ID"'"}'
    py get "$BODY" "$HDR" "t" >"$T/main-get.txt" 2>/dev/null
    if [ -s "$T/torn-get.txt" ] && cmp -s "$T/torn-get.txt" "$T/main-get.txt"; then
      pass "[restart] the instance that cut a torn tail answers the same text as the main one"
    else
      fail "[restart] the instance that cut a torn tail answers the same text as the main one" "answers differ"
    fi
  else
    fail "[restart] a log with a torn tail starts" "log: $(head -c 300 "$T/torn.log")"
  fi
  stop_server "$TORN_PID" TERM
  head -c 30 /dev/urandom >>"$T/data-bad/club.dlog"
  head -c 104 /dev/zero >>"$T/data-bad/club.dlog"
  SIZE_BAD=$(stat -c %s "$T/data-bad/club.dlog")
  OUT=$(timeout 10 "$CLUBD_BIN" serve --dir "$T/data-bad" --port "$(py freeport)" --credentials "$CRED_OK" 2>&1 </dev/null)
  RC=$?
  if [ "$RC" = 1 ] && printf '%s\n' "$OUT" | grep -Eq '^clubd: cannot open the event log: the event log is corrupt$' \
    && ! printf '%s\n' "$OUT" | grep -q '^serving ' && [ "$(stat -c %s "$T/data-bad/club.dlog")" = "$SIZE_BAD" ]; then
    pass "[restart] a damaged record in the middle of the log refuses to start (exit 1, 'the event log is corrupt') and leaves the file alone"
  else
    fail "[restart] a damaged record in the middle of the log refuses to start" "exit $RC: $(printf '%s' "$OUT" | head -c 200)"
  fi
else
  skip "[restart] replay after a restart and after SIGKILL" "needs CLUBD_BIN (the script restarts its own server)"
fi

# --------------------------------------------------------------------------
# 17. Rules that hold for every answer seen above.
# --------------------------------------------------------------------------
if [ "$MAXTEXT" -le 24000 ]; then
  pass "[text] no tool text was longer than 24,000 bytes (longest $MAXTEXT)"
else
  fail "[text] no tool text was longer than 24,000 bytes" "longest was $MAXTEXT bytes"
fi
if grep -Eq '[0-9]{2}:[0-9]{2}(:[0-9]{2})?Z|[0-9]T[0-9]{2}:[0-9]{2}|\bUTC\b' "$ALLTEXTS"; then
  fail "[text] times in tool texts are local, never UTC" "found: $(grep -Em2 '[0-9]{2}:[0-9]{2}(:[0-9]{2})?Z|[0-9]T[0-9]{2}:[0-9]{2}|\bUTC\b' "$ALLTEXTS" | head -c 200)"
else
  pass "[text] times in tool texts are local, never UTC (list_upcoming_events keeps its wave 1 UTC JSON)"
fi

# --------------------------------------------------------------------------
printf '\n%d passed, %d failed, %d skipped, %d warnings\n' "$n_pass" "$n_fail" "$n_skip" "$n_warn"
[ "$n_fail" -eq 0 ] || exit 1
exit 0
