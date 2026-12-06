#!/bin/bash
# usage, from the repository root: lib/drv/root/tests/mutate.sh
# one line per mutant (directed tests failed or not, fuzz killed or not); the last line is SURVIVORS n,
# a survivor being a mutant that no directed test or no fuzz run kills
export BUCK2_BIN=${BUCK2_BIN:-/home/mihail/orca-docker/dev-image/buck2}
exec /usr/bin/python3 -I - <<'PY'
import subprocess, os, json
root = 'lib/drv/rootslots/src/'
muts = [
 ('misbound tick: any entry is a tick', 'rootslots_wire.c', '    if (entry != &clock_tick_entry) return false;\n', '    if (entry == NULL) return false;\n'),
 ('second tick of a subsystem taken', 'rootslots_wire.c', 'if (row == NULL || row->tick_kind != 0) return false;', 'if (row == NULL) return false;'),
 ('refusal not bound to the clock', 'rootslots_wire.c', 'if (entry == &ev_rt_step_refused_entry) return root_slot_add(wiring, wish, ROOT_SLOT_CLOCK);', 'if (entry == &ev_rt_step_refused_entry) return true;'),
 ('refusal bound to the socket slot', 'rootslots_wire.c', 'if (entry == &ev_rt_step_refused_entry) return root_slot_add(wiring, wish, ROOT_SLOT_CLOCK);', 'if (entry == &ev_rt_step_refused_entry) return root_slot_add(wiring, wish, ROOT_SLOT_SOCKET);'),
 ('refusal of a system without ticks taken', 'rootslots_wire.c', '    return lone_refusal(wiring, system, kind);\n', '    return lone_refusal(wiring, system, kind) && false;\n'),
 ('wake not bound to the clock slot', 'rootslots_wire.c', '    row->wake_kind = wish->kind;\n    return root_slot_add(wiring, wish, ROOT_SLOT_CLOCK);\n', '    row->wake_kind = wish->kind;\n    return true;\n'),
 ('wake without its tick taken', 'rootslots_wire.c', '    if (lone_wake(wiring, system, kind)) return true;\n', '    if (lone_wake(wiring, system, kind) && false) return true;\n'),
 ('unbound wake outlet skipped', 'rootslots_outlets.c', 'if (outlet_kind == EV_KIND_STEP_REFUSED || bound(wiring, index, outlet_kind)) continue;', 'if (outlet_kind == EV_KIND_STEP_REFUSED || root_entry_of(found, outlet_kind) == &clock_wake_entry || bound(wiring, index, outlet_kind)) continue;'),
 ('drop takes wakes', 'rootslots_outlets.c', 'entry == &io_line_entry || entry == &clock_wake_entry ||', 'entry == &io_line_entry ||'),
]
TESTS = ['root_clock_test', 'root_bindings_test']
BUCK = 'GIT_DIR=/nonexistent-for-buck2-identity gate/tools/buck2 build %s --target-platforms toolchains//:%s --console simple --show-full-output 2>/dev/null'
def run(cmd):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True).stdout
def tests_failed():
    targets = ' '.join('//lib/drv/root:%s_results' % name for name in TESTS)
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
    output = run(BUCK % ('//lib/drv/root:root_wiring_fuzz__bin', 'linux_fuzz')).split()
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
