#!/bin/bash
# usage, from the repository root: lib/drv/root/tests/mutate.sh
# one line per mutant (directed tests failed or not, fuzz killed or not); the last line is SURVIVORS n,
# a survivor being a mutant that no directed test or no fuzz run kills (a group without a fuzz: its directed tests alone);
# a fuzz run starts from the inputs in <package>/tests/seeds/<fuzz>/ when that folder exists
export BUCK2_BIN=${BUCK2_BIN:-/home/mihail/orca-docker/dev-image/buck2}
exec /usr/bin/python3 -I - <<'PY'
import subprocess, os, json
muts = [
 ('root', 'misbound tick: any entry is a tick', 'rootslots_wire.c', '    if (entry != &clock_tick_entry) return false;\n', '    if (entry == NULL) return false;\n'),
 ('root', 'second tick of a subsystem taken', 'rootslots_wire.c', 'if (row == NULL || row->tick_kind != 0) return false;', 'if (row == NULL) return false;'),
 ('root', 'refusal not bound to the clock', 'rootslots_wire.c', 'if (entry == &ev_rt_step_refused_entry) return root_slot_add(wiring, wish, ROOT_SLOT_CLOCK);', 'if (entry == &ev_rt_step_refused_entry) return true;'),
 ('root', 'refusal bound to the socket slot', 'rootslots_wire.c', 'if (entry == &ev_rt_step_refused_entry) return root_slot_add(wiring, wish, ROOT_SLOT_CLOCK);', 'if (entry == &ev_rt_step_refused_entry) return root_slot_add(wiring, wish, ROOT_SLOT_SOCKET);'),
 ('root', 'refusal of a system without ticks taken', 'rootslots_wire.c', '    return lone_refusal(wiring, system, kind);\n', '    return lone_refusal(wiring, system, kind) && false;\n'),
 ('root', 'wake not bound to the clock slot', 'rootslots_wire.c', '    row->wake_kind = wish->kind;\n    return root_slot_add(wiring, wish, ROOT_SLOT_CLOCK);\n', '    row->wake_kind = wish->kind;\n    return true;\n'),
 ('root', 'wake without its tick taken', 'rootslots_wire.c', '    if (lone_wake(wiring, system, kind)) return true;\n', '    if (lone_wake(wiring, system, kind) && false) return true;\n'),
 ('root', 'unbound wake outlet skipped', 'rootslots_outlets.c', 'if (outlet_kind == EV_KIND_STEP_REFUSED || bound(wiring, index, outlet_kind)) continue;', 'if (outlet_kind == EV_KIND_STEP_REFUSED || root_entry_of(found, outlet_kind) == &clock_wake_entry || bound(wiring, index, outlet_kind)) continue;'),
 ('root', 'drop takes wakes', 'rootslots_outlets.c', 'entry == &io_line_entry || entry == &clock_wake_entry ||', 'entry == &io_line_entry ||'),
 ('root', 'call needs no blob_stored', 'rootslots_wire.c', '    if (row.stored_kind == EVHOST_NONE) return false;\n    return keep_store', '    if (row.stored_kind == EVHOST_NONE && false) return false;\n    return keep_store'),
 ('root', 'call needs part and close again', 'rootslots_wire.c', '    if (!add_answer_store(wiring, system, wish)) return false;', '    if (!add_store(wiring, system, wish) || !add_answer_store(wiring, system, wish)) return false;'),
 ('root', 'call row says it writes', 'rootslots_wire.c', '.stored_only = true,', '.stored_only = false,'),
 ('root', 'store after a call keeps the answer row', 'rootslots_wire.c', '        if (!row->stored_only) *known = *row;\n', ''),
 ('root', 'call after a store drops its writes', 'rootslots_wire.c', '        if (!row->stored_only) *known = *row;\n', '        *known = *row;\n'),
 ('root', 'store needs no close', 'rootslots_wire.c', 'if (row.part_kind == EVHOST_NONE || row.close_kind == EVHOST_NONE || row.stored_kind == EVHOST_NONE) return false;', 'if (row.part_kind == EVHOST_NONE || row.stored_kind == EVHOST_NONE) return false;'),
 ('root', 'store needs no part', 'rootslots_wire.c', 'if (row.part_kind == EVHOST_NONE || row.close_kind == EVHOST_NONE || row.stored_kind == EVHOST_NONE) return false;', 'if (row.close_kind == EVHOST_NONE || row.stored_kind == EVHOST_NONE) return false;'),
 ('blobs', 'answer row must keep part and close apart', 'blobs_store.c', '    if (row->stored_only) return true;\n', ''),
 ('blobs', 'part and close of an answer row are used', 'blobs_store.c', '    return !row->stored_only && (row->part_kind == kind || row->close_kind == kind);', '    return row->part_kind == kind || row->close_kind == kind;'),
 ('blobs', 'part and close of a new answer row clash', 'blobs_store.c', '    return !row->stored_only && (row_uses(earlier, row->part_kind)', '    return (row_uses(earlier, row->part_kind)'),
 ('blobs', 'stored kinds never clash', 'blobs_store.c', '    if (row_uses(earlier, row->stored_kind)) return true;', '    if (row_uses(earlier, row->stored_kind) && false) return true;'),
 ('blobs', 'part may equal close', 'blobs_store.c', '    if (row->part_kind == row->close_kind) return false;\n', ''),
 ('blobs', 'an answer row takes parts', 'blobs_names.c', 'if (row->system != system || row->stored_only) continue;', 'if (row->system != system) continue;'),
 ('blobs', 'a close is taken as a part', 'blobs_names.c', '        *is_close = row->close_kind == kind;', '        *is_close = false;'),
 ('venue', 'venue inbox of four inputs again', 'venue_system.h', 'VENUE_INBOX_INPUTS = 5,', 'VENUE_INBOX_INPUTS = 4,'),
]
GROUPS = {
 'root': ('lib/drv/rootslots/src/', 'lib/drv/root', ['root_clock_test', 'root_bindings_test', 'root_store_test'], 'root_wiring_fuzz'),
 'blobs': ('lib/drv/blobs/src/', 'lib/drv/blobs', ['blobs_rows_test', 'blobs_init_test', 'blobs_parts_test'], 'blobs_rows_fuzz'),
 'venue': ('systems/venue/system/', 'lib/sim/hostsim', ['hostsim_cadence_test'], None),
}
BUCK = 'GIT_DIR=/nonexistent-for-buck2-identity gate/tools/buck2 build %s --target-platforms toolchains//:%s --console simple --show-full-output 2>/dev/null'
def run(cmd):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True).stdout
def tests_failed(package, tests):
    targets = ' '.join('//%s:%s_results' % (package, name) for name in tests)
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
    return failed if seen == len(tests) else -1
def seed_option(package, fuzz):
    folder = '%s/tests/seeds/%s' % (package, fuzz)
    if not os.path.isdir(folder):
        return ''
    return ' -seed_inputs=' + ','.join(os.path.join(folder, name) for name in sorted(os.listdir(folder)))
def fuzz_killed(package, fuzz):
    if fuzz is None:
        return True
    output = run(BUCK % ('//%s:%s__bin' % (package, fuzz), 'linux_fuzz')).split()
    if len(output) < 2 or not os.path.isfile(output[-1]):
        return None
    done = run('setarch -R %s -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048 -artifact_prefix=buck-out/mutate-%s 2>&1 | grep -c "^Done"' % (output[-1], seed_option(package, fuzz)))
    return done.strip() != '1'
survivors = 0
for group, name, file, old, new in muts:
    source, package, tests, fuzz = GROUPS[group]
    path = source + file
    text = open(path).read()
    if text.count(old) != 1:
        print('MISSING', name); survivors += 1; continue
    open(path, 'w').write(text.replace(old, new, 1))
    try:
        failed, killed_by_fuzz = tests_failed(package, tests), fuzz_killed(package, fuzz)
    finally:
        open(path, 'w').write(text)
    killed = failed > 0 and killed_by_fuzz is True
    survivors += 0 if killed else 1
    verdict = 'BUILD FAILED' if failed < 0 else '%d failed' % failed if failed else 'SURVIVED'
    fuzzed = 'BUILD FAILED' if killed_by_fuzz is None else 'killed' if killed_by_fuzz else 'SURVIVED'
    print(name, '| tests', verdict, '| fuzz', fuzzed, flush=True)
print('SURVIVORS', survivors)
PY
