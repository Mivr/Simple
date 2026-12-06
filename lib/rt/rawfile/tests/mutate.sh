#!/bin/bash
# usage, from the repository root: lib/rt/rawfile/tests/mutate.sh
# mutants of rawfile_resolve (P710a, format2.md 5.1): one line per mutant (directed tests failed or not, the
# repeatable open fuzz killed or not); the last line is SURVIVORS n, a survivor being a mutant that no directed
# test or no fuzz run kills
export BUCK2_BIN=${BUCK2_BIN:-/home/mihail/orca-docker/dev-image/buck2}
exec /usr/bin/python3 -I - <<'PY'
import subprocess, os, json
root = 'lib/rt/rawfile/src/'
muts = [
 ('range: <= becomes <', 'rawfile_resolve.c', 'return origin_bytes <= limit', 'return origin_bytes < limit'),
 ('range: the synced end instead of the group', 'rawfile_resolve.c', 'uint64_t limit = record->group < file->synced_end ? record->group : file->synced_end;', 'uint64_t limit = file->synced_end;'),
 ('range: the group instead of the synced end', 'rawfile_resolve.c', 'uint64_t limit = record->group < file->synced_end ? record->group : file->synced_end;', 'uint64_t limit = record->group < file->synced_end ? record->group : record->group;'),
 ('range: an offset past the limit not refused', 'rawfile_resolve.c', 'if (origin_bytes == 0 || record->origin.offset > limit) return false;', 'if (origin_bytes == 0) return false;'),
 ('type not checked', 'rawfile_resolve.c', 'if (origin->type != RAWFILE_EVENT) return false;', ''),
 ('system not checked', 'rawfile_resolve.c', 'if (origin->system != record->origin.system || origin->head.seq', 'if (origin->head.seq'),
 ('seq not checked', 'rawfile_resolve.c', ' || origin->head.seq != record->origin.seq) return false;', ') return false;'),
 ('len not checked', 'rawfile_resolve.c', 'return origin->head.len == record->head.len && origin->head.time_us', 'return origin->head.time_us'),
 ('time not checked', 'rawfile_resolve.c', ' && origin->head.time_us == record->head.time_us;', ';'),
 ('crc compare gone', 'rawfile_resolve.c', 'return origin->crc == record->origin.crc;', 'return true;'),
 ('format 1 payload compare gone', 'rawfile_resolve.c', 'return memcmp(record->payload, origin->payload, record->head.len) == 0;', 'return true;'),
 ('read size 8 more', 'rawfile_resolve.c', 'read_origin(file, record->origin.offset, window, origin_bytes);', 'read_origin(file, record->origin.offset, window, origin_bytes + 8u);'),
 ('read size 8 less', 'rawfile_resolve.c', 'read_origin(file, record->origin.offset, window, origin_bytes);', 'read_origin(file, record->origin.offset, window, origin_bytes - 8u);'),
 ('payload not set', 'rawfile_resolve.c', '    record->payload = origin.payload;\n', ''),
]
TESTS = ['resolve', 'reference']
BUCK = 'GIT_DIR=/nonexistent-for-buck2-identity gate/tools/buck2 build %s --target-platforms toolchains//:%s --console simple --show-full-output 2>/dev/null'
def run(cmd):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True).stdout
def tests_failed():
    targets = ' '.join('//lib/rt/rawfile:rawfile_%s_test_results' % name for name in TESTS)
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
    output = run(BUCK % ('//lib/rt/rawfile:rawfile_open_fuzz__bin', 'linux_fuzz')).split()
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
