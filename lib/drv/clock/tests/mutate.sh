#!/bin/bash
# usage, from the repository root: lib/drv/clock/tests/mutate.sh
# one line per mutant (directed tests failed or not, fuzz killed or not); the last line is SURVIVORS n,
# a survivor being a mutant that no directed test or no fuzz run kills
export BUCK2_BIN=${BUCK2_BIN:-/home/mihail/orca-docker/dev-image/buck2}
exec /usr/bin/python3 -I - <<'PY'
import subprocess, os, json
root = 'lib/drv/clock/src/'
muts = [
 ('again ignored no more', 'drvclock_take.c', '    if (delivery->again) return true;\n', ''),
 ('from above the second taken', 'drvclock_take.c', 'wake.from_s != 0 && wake.from_s <= second', 'wake.from_s != 0'),
 ('after of 0 not raised to 1', 'drvclock_take.c', 'wake.after_s > 1 ? wake.after_s : 1', 'wake.after_s'),
 ('due kept at the latest', 'drvclock_take.c', 'due < state->due_s', 'due > state->due_s'),
 ('second past last not required', 'drvclock_turn.c', 'state->due_s <= second && second > state->last_s', 'state->due_s <= second'),
 ('due one second early', 'drvclock_turn.c', 'state->due_s <= second && second', 'state->due_s <= second + 1u && second'),
 ('no due taken as due', 'drvclock_turn.c', 'return state->due_s != 0 && state->due_s', 'return state->due_s'),
 ('asked moved while held', 'drvclock_turn.c', 'if (!state->holding) state->asked_s = clock_driver->now_s;', 'state->asked_s = clock_driver->now_s;'),
 ('no settle on a take', 'drvclock_take.c', '    drvclock_settle(clock_driver);\n', ''),
 ('refusal without a cause counted', 'drvclock_take.c', '    if (delivery->head.cause == 0) return true;\n', ''),
 ('refusal ticks every system', 'drvclock_take.c', 'if (clock_driver->bindings[index].system == delivery->system) lower_due', 'lower_due'),
 ('refusal two seconds on', 'drvclock_take.c', 'drvclock_sum(delivery_second(clock_driver), 1)', 'drvclock_sum(delivery_second(clock_driver), 2)'),
 ('backward reading not held', 'drvclock.c', 'return reading > clock_driver->reading_ms ? reading : clock_driver->reading_ms;', 'return reading;'),
 ('first dense tick misses second 0', 'drvclock_turn.c', 'uint32_t counted = state->ticked || !dense ? 1u : 0u;', 'uint32_t counted = 1u;'),
 ('full inbox beside stops the run', 'drvclock_turn.c', '    if (result == EVHOST_FULL) return DRV_HELD;\n', ''),
]
TESTS = ['init', 'wake', 'turn', 'hold', 'refusal', 'dense', 'rules']
BUCK = 'GIT_DIR=/nonexistent-for-buck2-identity gate/tools/buck2 build %s --target-platforms toolchains//:%s --console simple --show-full-output 2>/dev/null'
def run(cmd):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True).stdout
def tests_failed():
    targets = ' '.join('//lib/drv/clock:drvclock_%s_test_results' % name for name in TESTS)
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
    output = run(BUCK % ('//lib/drv/clock:drvclock_fuzz__bin', 'linux_fuzz')).split()
    if len(output) < 2 or not os.path.isfile(output[-1]):
        return None
    done = run('setarch -R %s -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048 -artifact_prefix=buck-out/mutate- 2>&1 | grep -c "^Done"' % output[-1])
    return done.strip() != '1'
survivors = 0
for name, file, old, new in muts:
    path = root + file
    text = open(path).read()
    if text.count(old) != 1:
        print('MISSING', name); survivors += 1; continue
    open(path, 'w').write(text.replace(old, new, 1))
    try:
        failed, fuzz = tests_failed(), fuzz_killed()
    finally:
        open(path, 'w').write(text)
    killed = failed > 0 and fuzz is True
    survivors += 0 if killed else 1
    tests = 'BUILD FAILED' if failed < 0 else '%d failed' % failed if failed else 'SURVIVED'
    fuzzed = 'BUILD FAILED' if fuzz is None else 'killed' if fuzz else 'SURVIVED'
    print(name, '| tests', tests, '| fuzz', fuzzed, flush=True)
print('SURVIVORS', survivors)
PY
