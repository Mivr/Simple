#!/bin/bash
# usage, from the repository root: tools/convert/front/tests/mutate.sh
# one line per mutant (directed tests failed or not, fuzz killed or not); the last line is SURVIVORS n,
# a survivor being a mutant that no directed test or no fuzz run kills
export BUCK2_BIN=${BUCK2_BIN:-/home/mihail/orca-docker/dev-image/buck2}
exec /usr/bin/python3 -I - <<'PY'
import subprocess, os, json
root = 'tools/convert/front/src/'
muts=[
 ('opened kind check removed','front_convert_opened.c','if (!kind_known(old->kind)) return "kind";','if (false && !kind_known(old->kind)) return "kind";'),
 ('opened reserved check removed','front_convert_opened.c','if (old->reserved != 0) return "reserved";','if (false && old->reserved != 0) return "reserved";'),
 ('subject check removed','front_convert_opened.c','if (front_convert_zero(old->subject, OLD_NOTIFY_SUBJECT_BYTES)) return "subject";','if (false && front_convert_zero(old->subject, OLD_NOTIFY_SUBJECT_BYTES)) return "subject";'),
 ('title zero tail check removed','front_convert_opened.c','if (length == 0 || !front_convert_zero(bytes + length, OLD_NOTIFY_TITLE_BYTES - length)) return false;','if (length == 0 || (false && !front_convert_zero(bytes + length, OLD_NOTIFY_TITLE_BYTES - length))) return false;'),
 ('put_note maps to mark_done','front_convert_refused.c','return command == OLD_NOTIFY_PUT_NOTE ? NOTIFY_REQUEST_PUT_NOTE : 0;','return command == OLD_NOTIFY_PUT_NOTE ? NOTIFY_REQUEST_MARK_DONE : 0;'),
 ('pool check off by one','front_convert_done.c','return fault->value > ALERTS_NOTE_POOL;','return fault->value > ALERTS_NOTE_POOL + 1;'),
 ('note max check removed','front_convert_done.c','if (old->note_len > OLD_NOTIFY_NOTE_MAX) return true;','if (false && old->note_len > OLD_NOTIFY_NOTE_MAX) return true;'),
 ('last part exactness removed','front_convert_done.c','return part->part + 1u != part->n_parts || total == front->done.note_len;','return part->part + 1u != part->n_parts || total > 0u;'),
 ('cut on another record removed','front_convert.c','if (front->held && record->type != OLD_NOTIFY_NOTE_SET) return front_convert_cut(front, frame);',''),
 ('cut at flush removed','front_convert.c','return front->held ? front_convert_cut(front, frame) : CONVERT_OK;','return front->held && false ? front_convert_cut(front, frame) : CONVERT_OK;'),
 ('part field check removed','front_convert_done.c','if (!textparts_part_ok(part) || part->field != OLD_NOTIFY_NOTE_FIELD) return false;','if (!textparts_part_ok(part)) return false;'),
 ('refused reserved check removed','front_convert_refused.c','return old->reserved != 0 ? "reserved" : NULL;','return NULL;'),
 ('done reserved check removed','front_convert_done.c','if (!front_convert_zero(old->reserved, sizeof old->reserved)) return true;','if (false && !front_convert_zero(old->reserved, sizeof old->reserved)) return true;'),
 ('trailing bytes check removed','front_convert.c','if (!front_convert_zero(record->payload + row->old_bytes, CONVERT_OLD_PAYLOAD_BYTES - row->old_bytes)) {','if (false && !front_convert_zero(record->payload + row->old_bytes, CONVERT_OLD_PAYLOAD_BYTES - row->old_bytes)) {'),
 ('version check removed','front_convert.c','if (row == NULL || record->version != OLD_NOTIFY_VERSION) return CONVERT_UNMAPPED;','if (row == NULL) return CONVERT_UNMAPPED;'),
]
TESTS = ['front_kind', 'front_delivery', 'front_fold', 'front_stops', 'front_note']
BUCK = 'GIT_DIR=/nonexistent-for-buck2-identity gate/tools/buck2 build %s --target-platforms toolchains//:%s --console simple --show-full-output 2>/dev/null'
def run(cmd):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True).stdout
def tests_failed():
    targets = ' '.join('//tools/convert/front:%s_test_results' % name for name in TESTS)
    lines = run(BUCK % (targets, 'linux_release')).splitlines()
    seen, failed = 0, False
    for line in lines:
        parts = line.split(None, 1)
        if len(parts) < 2 or not os.path.isfile(parts[1].strip()):
            continue
        seen += 1
        for record in open(parts[1].strip()):
            if record.strip() and '"status"' in record and json.loads(record).get('status') != 'pass':
                failed = True
    return failed or seen == 0
def fuzz_killed():
    binary = run(BUCK % ('//tools/convert/front:front_fuzz__bin', 'linux_fuzz')).split()[-1]
    done = run('setarch -R %s -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048 -artifact_prefix=/tmp/mutate- 2>&1 | grep -c "^Done"' % binary)
    return done.strip() != '1'
survivors = 0
for name, file, old, new in muts:
    path = root + file
    text = open(path).read()
    if old not in text:
        print('MISSING', name); survivors += 1; continue
    open(path, 'w').write(text.replace(old, new, 1))
    try:
        tests, fuzz = tests_failed(), fuzz_killed()
    finally:
        open(path, 'w').write(text)
    survivors += 0 if tests and fuzz else 1
    print(name, '| tests', 'killed' if tests else 'SURVIVED', '| fuzz', 'killed' if fuzz else 'SURVIVED', flush=True)
print('SURVIVORS', survivors)
PY
