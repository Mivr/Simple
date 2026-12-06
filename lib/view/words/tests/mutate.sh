#!/bin/bash
# usage, from the repository root: lib/view/words/tests/mutate.sh
# one line per mutant (directed tests failed or not, fuzz killed or not); the last line is SURVIVORS n,
# a survivor being a mutant that no directed test or no fuzz run kills
export BUCK2_BIN=${BUCK2_BIN:-/home/mihail/orca-docker/dev-image/buck2}
exec /usr/bin/python3 -I - <<'PY'
import subprocess, os, json
root = 'lib/view/words/src/'
muts = [
 ('date held one day early', 'words_time.c', 'words_held(day, WORDS_FIRST_DAY, WORDS_LAST_DAY)', 'words_held(day, WORDS_FIRST_DAY - 1, WORDS_LAST_DAY)'),
 ('date not held at the top', 'words_time.c', 'return (int32_t)words_held(day, WORDS_FIRST_DAY, WORDS_LAST_DAY);', 'return (int32_t)words_held(day, WORDS_FIRST_DAY, INT64_MAX);'),
 ('date held one day late', 'words_time.c', 'words_held(day, WORDS_FIRST_DAY, WORDS_LAST_DAY)', 'words_held(day, WORDS_FIRST_DAY, WORDS_LAST_DAY + 1)'),
 ('tens digit lost', 'words_time.c', "place[0] = (char)('0' + value / DECIMAL % DECIMAL);", "place[0] = (char)('0' + value % DECIMAL);"),
 ('clock of a negative local', 'words_time.c', '(local % SECONDS_DAY + SECONDS_DAY) % SECONDS_DAY', 'local % SECONDS_DAY'),
 ('time first bound at 0', 'words_time.c', 'words_held(utc, base < 0 ? -base : 0,', 'words_held(utc, 0,'),
 ('time last bound ignores the base', 'words_time.c', 'SECONDS_DAY - 1 - base)', 'SECONDS_DAY - 1)'),
 ('clock last bound an hour short', 'words_time.c', 'words_held(utc, 0, words_days_shown * SECONDS_DAY - 1)', 'words_held(utc, 0, words_days_shown * SECONDS_DAY - 3601)'),
 ('base offset not held', 'words_time.c', 'return words_held(base_offset_s, -WORDS_BASE_LIMIT_S, WORDS_BASE_LIMIT_S);', 'return base_offset_s;'),
 ('time without summer time', 'words_time.c', 'int64_t local = held + eutime_offset_s(held, (int32_t)base);', 'int64_t local = held + base;'),
 ('hours sign lost', 'words_time.c', '    if (minutes < 0) rows_literal(builder, "-");\n', ''),
 ('minutes of a hundred', 'words_time.c', '(int64_t)(size % MINUTES_HOUR)', '(int64_t)(size % 100u)'),
 ('cents sign lost', 'words_money.c', "    if (cents < 0) place[length++] = '-';\n", ''),
 ('cents tens digit', 'words_money.c', "(char)('0' + fraction / DECIMAL)", "(char)('0' + fraction % DECIMAL)"),
 ('units last digit lost', 'words_money.c', '} while (value != 0);', '} while (value > 9);'),
 ('noun one for zero', 'words_money.c', 'count == 1u ? noun->one : noun->many', 'count <= 1u ? noun->one : noun->many'),
 ('noun one for two', 'words_money.c', 'count == 1u ? noun->one : noun->many', 'count == 2u ? noun->one : noun->many'),
 ('plus not for zero', 'words_money.c', 'if (cents >= 0) rows_literal(builder, "+");', 'if (cents > 0) rows_literal(builder, "+");'),
 ('euro word lost', 'words_money.c', '    rows_literal(builder, " EUR");\n}', '}'),
 ('unknown code not numbered', 'words_money.c', '    rows_literal(builder, "currency ");\n', ''),
 ('euro shown for euro', 'words_money.c', '    if (currency == EURO_CURRENCY_EUR) return;\n', ''),
 ('no euro value unsaid', 'words_money.c', '        rows_literal(builder, " (no euro value)");\n', ''),
 ('a code row lost', 'words_money.c', '{949, "TRY"},', '{949, "TRL"},'),
 ('uuid dash moved', 'words_uuid.c', 'index == 10;', 'index == 11;'),
 ('uuid low nibble', 'words_uuid.c', 'words_hex[identity[index] & 15u]', 'words_hex[identity[index] & 7u]'),
]
TESTS = ['date', 'time', 'money', 'uuid']
BUCK = 'GIT_DIR=/nonexistent-for-buck2-identity gate/tools/buck2 build %s --target-platforms toolchains//:%s --console simple --show-full-output 2>/dev/null'
def run(cmd):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True).stdout
def tests_failed():
    targets = ' '.join('//lib/view/words:words_%s_test_results' % name for name in TESTS)
    lines = run(BUCK % (targets, 'linux_release')).splitlines()
    seen, failed = 0, 0
    for line in lines:
        parts = line.split(None, 1)
        if len(parts) < 2 or not os.path.isfile(parts[1].strip()):
            continue
        seen += 1
        for record in open(parts[1].strip()):
            if record.strip() and '"status"' in record and json.loads(record).get('status') != 'pass':
                failed += 1
    return failed if seen == len(TESTS) else -1
def fuzz_killed():
    output = run(BUCK % ('//lib/view/words:words_fuzz__bin', 'linux_fuzz')).split()
    if len(output) < 2 or not os.path.isfile(output[-1]):
        return None
    done = run('setarch -R %s -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048 -artifact_prefix=buck-out/mutate- 2>&1 | grep -c "^Done"' % output[-1])
    return done.strip() != '1'
survivors = 0
for name, file, old, new in muts:
    path = root + file
    text = open(path).read()
    if text.count(old) != 1:
        print('MISSING', name, flush=True); survivors += 1; continue
    open(path, 'w').write(text.replace(old, new, 1))
    try:
        failed, fuzz = tests_failed(), fuzz_killed()
    finally:
        open(path, 'w').write(text)
    killed = failed > 0 and fuzz is True
    survivors += 0 if killed else 1
    print('%-36s tests failed %3d, fuzz %s%s' % (name, failed, 'killed' if fuzz else 'survived', '' if killed else '  SURVIVED'), flush=True)
print('SURVIVORS', survivors, flush=True)
PY
