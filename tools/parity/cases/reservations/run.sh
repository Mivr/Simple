#!/usr/bin/env bash
# The reservation cases of plan/wave5/port.md section 6 on both runners, with both dumps compared after every case.
# usage: run.sh <work directory> [name part ...]
# The six programs come from the environment: PARITY_OLD, PARITY_NEW, DUMP_OLD, DUMP_NEW, PARITY_COMPARE, PARITY_SWEEP
# and SEED_TOP (see README.md for the build line). The work directory must lie under /data; nothing else is written.
set -u

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)" || exit 2
root="$(cd "$here/../../../.." && pwd)" || exit 2
work="${1:-}"
if [ -z "$work" ] || [ "${work#/data/}" = "$work" ]; then
    echo "usage: run.sh <work directory under /data> [name part ...]" >&2
    exit 2
fi
shift
for program in PARITY_OLD PARITY_NEW DUMP_OLD DUMP_NEW PARITY_COMPARE PARITY_SWEEP SEED_TOP; do
    if [ ! -x "${!program:-}" ]; then
        echo "run.sh: $program is not an executable program" >&2
        exit 2
    fi
done

accepted="$root/tools/parity/accepted/reservations.txt"
golden="$root/tools/parity/golden/tools_list.json"
filters=("$@")
mkdir -p "$work/seeds/full" "$work/seeds/typical" "$work/seeds/top" "$work/seeds/pool" "$work/cases" "$work/out" || exit 2
passed=0
failed=0
failures=()

prepare() {
    local name="$1" from="$2" source="$here/cases/prep/$1.case"
    mkdir -p "$work/seeds/$name" || return 1
    sed "1s/.*/case prep-$name/" "$source" > "$work/cases/prep-$name.case"
    "$PARITY_OLD" sim "$work/cases/prep-$name.case" "$work/seeds/$from/club.dlog" "$work/prep-$name.txt" \
        "$work/seeds/$name/club.dlog" > /dev/null || return 1
}

make_seeds() {
    if [ ! -s "$work/seeds/full/club.dlog" ]; then
        "$PARITY_OLD" seed "$work/seeds/full" || return 1
    fi
    head -c $((32 + 104 * 600)) "$work/seeds/full/club.dlog" > "$work/seeds/typical/club.dlog" || return 1
    "$SEED_TOP" "$work/seeds/typical/club.dlog" "$work/seeds/top" || return 1
    prepare pool full || return 1
}

wanted() {
    local part
    [ "${#filters[@]}" -eq 0 ] && return 0
    for part in "${filters[@]}"; do
        case "$1" in *"$part"*) return 0 ;; esac
    done
    return 1
}

run_case() {
    local seed="$1" source="$2" id="$3" seedfile="-" out="$work/out/$3"
    [ "$seed" = "empty" ] || seedfile="$work/seeds/$seed/club.dlog"
    rm -rf "$out"
    mkdir -p "$out/old" "$out/new" || return 1
    sed "1s/.*/case $id/" "$source" > "$work/cases/$id.case"
    "$PARITY_OLD" sim "$work/cases/$id.case" "$seedfile" "$out/old.txt" "$out/old/club.dlog" 2> "$out/old.err" || return 1
    "$PARITY_NEW" sim "$work/cases/$id.case" "$seedfile" "$out/new.txt" "$out/new/events.raw" 2> "$out/new.err" || return 1
    "$DUMP_OLD" "$out/old" > "$out/old.dump" 2> "$out/dump_old.err" || return 1
    "$DUMP_NEW" "$out/new" events.raw > "$out/new.dump" 2> "$out/dump_new.err" || return 1
    "$PARITY_COMPARE" "$id" "$out/old.txt" "$out/new.txt" "$out/old.dump" "$out/new.dump" "$accepted" > "$out/report.txt" 2>&1
}

run_list_case() {
    local source="$2" id="$3" out="$work/out/$3"
    rm -rf "$out"
    mkdir -p "$out/old" "$out/new" || return 1
    sed "1s/.*/case $id/" "$source" > "$work/cases/$id.case"
    "$PARITY_OLD" sim "$work/cases/$id.case" - "$out/old.txt" "$out/old/club.dlog" 2> "$out/old.err" || return 1
    "$PARITY_NEW" sim "$work/cases/$id.case" - "$out/new.txt" "$out/new/events.raw" 2> "$out/new.err" || return 1
    "$DUMP_OLD" "$out/old" > "$out/old.dump" 2> "$out/dump_old.err" || return 1
    "$DUMP_NEW" "$out/new" events.raw > "$out/new.dump" 2> "$out/dump_new.err" || return 1
    cmp "$out/old.dump" "$out/new.dump" > "$out/report.txt" 2>&1 || return 1
    python3 -I -B "$here/listcheck.py" "$out/old.txt" "$out/new.txt" > "$out/report.txt" 2>&1
}

record() {
    local id="$1"
    if "${RUNNER:-run_case}" "$2" "$3" "$id"; then
        passed=$((passed + 1))
        echo "pass $id"
    else
        failed=$((failed + 1))
        failures+=("$id")
        echo "FAIL $id (see $work/out/$id)"
    fi
    rm -f "$work/out/$id/old/club.dlog" "$work/out/$id/new/events.raw"
}

each_case() {
    local seed="$1" directory="$2" file base
    for file in "$here/cases/$directory"/*.case; do
        [ -e "$file" ] || continue
        base="$(basename "$file" .case)"
        base="${base//_/-}"
        wanted "$base-$seed" && record "$base-$seed" "$seed" "$file"
    done
}

lists() {
    local file base
    for file in "$here"/cases/lists/*.case; do
        base="$(basename "$file" .case)"
        base="${base//_/-}"
        wanted "$base-lists" && RUNNER=run_list_case record "$base-lists" empty "$file"
    done
}

sweeps() {
    local seed="$1" file base
    for file in "$work"/sweep/reservations.*.case; do
        [ -e "$file" ] || continue
        base="$(basename "$file" .case)"
        base="sweep-${base//[._]/-}"
        wanted "$base-$seed" && record "$base-$seed" "$seed" "$file"
    done
}

make_seeds || { echo "run.sh: the seeds could not be made" >&2; exit 2; }
mkdir -p "$work/sweep" && "$PARITY_SWEEP" "$golden" "$work/sweep" || { echo "run.sh: the sweep failed" >&2; exit 2; }

each_case empty empty
sweeps_seeds=(empty typical full)
for seed in typical full; do
    each_case "$seed" shared
    each_case "$seed" "$seed"
done
each_case typical blocks
lists
each_case pool pool
each_case top top
for seed in "${sweeps_seeds[@]}"; do
    sweeps "$seed"
done

echo "run.sh: $passed passed, $failed failed"
for id in "${failures[@]}"; do
    echo "  $id"
done
[ "$failed" -eq 0 ]
