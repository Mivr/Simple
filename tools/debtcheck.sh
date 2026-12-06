#!/usr/bin/env bash
# The gate-debt ratchet of plan/wave5/gate-debt.md: the packages of lib/, apps/ and systems/ that hold a file changed between
# <base-rev> and the work tree (committed and uncommitted, untracked files too) are judged by the gate's tools/debt.sh against
# tools/debt/baseline.tsv. Exit 0: no finding beyond the baseline (or no package touched); 1: findings beyond it, printed;
# 2: usage error or the tool cannot run. Environment: RIGOR_GATE_DIR, RIGOR_CLANG, RIGOR_SYSROOT, RIGOR_MBEDTLS (defaults: the
# lead's paths), DEBTCHECK_BASELINE (default tools/debt/baseline.tsv of the work tree), DEBTCHECK_CELL (default simple), DEBTCHECK_BASE (the revision the touched set is taken against, default <base-rev>).
# A finding the gate prints beyond the baseline is credited as old debt (ruling CE3) when the baseline holds its key without the
# target (rule, file, function, detail) for some target, its count in its own target (the baseline's count there plus the printed
# ones) is at most the largest count any baseline target has for that key, and its value is at most the largest value any has.
# A duplicate-definition finding is credited (ruling CE4) when the baseline holds a duplicate-definition of the same name whose
# location list holds every location of the finding: a scan of some packages sees a part of the full run's list. A location the
# baseline does not list for that name, or a name it does not hold, stays beyond it, unless (ruling CE5) none of its location
# files and none of the BUCK files of their packages changed against the base: the duplicate was there, whole, at the base,
# and the full baseline run missed it because its judge batches did not put those targets together. indirect-cycle-possible
# is never credited.
# Credited findings are printed with the baseline target or locations that cover them; the exit is 1 only when a finding remains
# beyond the baseline.
set -u
export LC_ALL=C

stop() { echo "debtcheck: $1" >&2; exit 2; }

if [ "$#" -ne 1 ] || [ -z "$1" ]; then
    echo "usage: tools/debtcheck.sh <base-rev>" >&2
    exit 2
fi
base="${DEBTCHECK_BASE:-$1}"
root="$(git rev-parse --show-toplevel 2>/dev/null)" || stop "not inside a git work tree"
git -C "$root" rev-parse --verify --quiet "$base^{commit}" >/dev/null || stop "no such revision: $base"

changed_files() {
    git -C "$root" diff --name-only --no-renames "$base" -- || return 1
    git -C "$root" ls-files --others --exclude-standard
}

package_of() {
    local directory
    directory="$(dirname "$1")"
    while [ "$directory" != "." ] && [ "$directory" != "/" ]; do
        if [ -f "$root/$directory/BUCK" ]; then
            echo "$directory"
            return 0
        fi
        directory="$(dirname "$directory")"
    done
    return 1
}

touched_packages() {
    local file package
    while IFS= read -r file; do
        case "$file" in lib/* | apps/* | systems/*) ;; *) continue ;; esac
        package="$(package_of "$file")" && echo "$package"
    done | sort -u
}

outermost() {
    local package kept=() other inside
    while IFS= read -r package; do
        inside=0
        for other in "${kept[@]+"${kept[@]}"}"; do
            case "$package/" in "$other"/*) inside=1 ;; esac
        done
        [ "$inside" -eq 1 ] && continue
        kept+=("$package")
        echo "$package"
    done
}

credit() {
    awk -F'\t' -v baseline="$1" -v changed_list="$3" -v base="$4" '
        BEGIN {
            OFS = "\t"
            while ((getline entry < changed_list) > 0) if (entry != "") changed[entry] = 1
            close(changed_list)
            while ((getline entry < baseline) > 0) {
                if (split(entry, part, "\t") < 7) continue
                if (part[3] == "duplicate-definition") { places[part[6]] = places[part[6]] SUBSEP part[7]; continue }
                whole = part[3] OFS part[5] OFS part[6] OFS part[7]
                held[whole OFS part[4]] = part[1]
                if (!(whole in most_count) || part[1] + 0 > most_count[whole]) { most_count[whole] = part[1] + 0; owner[whole] = part[4] }
                if (!(whole in most_value) || part[2] + 0 > most_value[whole]) most_value[whole] = part[2] + 0
            }
        }
        function locations(detail, into,    text) {
            text = detail
            sub(/^\{"locations":\["/, "", text)
            sub(/"\]\}$/, "", text)
            return split(text, into, "\",\"")
        }
        function covering(name, detail,    lists, count, index_, held, wanted, wanted_count, place, inside, found) {
            count = split(places[name], lists, SUBSEP)
            wanted_count = locations(detail, wanted)
            for (index_ = 2; index_ <= count; index_++) {
                delete inside
                found = locations(lists[index_], held)
                for (place = 1; place <= found; place++) inside[held[place]] = 1
                for (place = 1; place <= wanted_count; place++) if (!(wanted[place] in inside)) break
                if (place > wanted_count) return lists[index_]
            }
            return ""
        }
        function package_buck(location,    directory, probe, entry) {
            directory = location
            while (sub(/\/[^\/]*$/, "", directory)) {
                probe = directory "/BUCK"
                if ((getline entry < probe) >= 0) { close(probe); return probe }
            }
            return ""
        }
        function unchanged(detail,    wanted, wanted_count, place, buck) {
            wanted_count = locations(detail, wanted)
            if (wanted_count == 0) return 0
            for (place = 1; place <= wanted_count; place++) {
                if (wanted[place] in changed) return 0
                buck = package_buck(wanted[place])
                if (buck == "" || buck in changed) return 0
            }
            return 1
        }
        $1 == "count" || NF < 5 { next }
        {
            rule[NR] = $1; target[NR] = $2; file = $3; sub(/:[0-9]*$/, "", file); detail = $5; value[NR] = ""
            if (match(detail, / value=[0-9]+$/)) { value[NR] = substr(detail, RSTART + 7) + 0; detail = substr(detail, 1, RSTART - 1) }
            key[NR] = $1 OFS file OFS $4 OFS detail; line[NR] = $0; name[NR] = $4; detail_of[NR] = detail
            printed[key[NR] OFS $2]++; order[++lines] = NR
        }
        END {
            for (index_ = 1; index_ <= lines; index_++) {
                at = order[index_]; known = key[at]
                if (rule[at] == "duplicate-definition") {
                    cover = covering(name[at], detail_of[at])
                    if (cover != "") { print "credited", line[at], "covered by the baseline locations " cover; credited++ }
                    else if (unchanged(detail_of[at])) { print "credited", line[at], "unchanged since " base; credited++ }
                    else remaining++
                    continue
                }
                fixed = rule[at] == "indirect-cycle-possible"
                count = held[known OFS target[at]] + printed[known OFS target[at]]
                old = !fixed && (known in most_count) && count <= most_count[known] && (value[at] == "" || value[at] <= most_value[known])
                if (old) { print "credited", line[at], "old debt of " owner[known]; credited++ }
                else remaining++
            }
            printf "debtcheck: %d finding(s) beyond the baseline credited as old debt, %d remaining\n", credited, remaining
            exit remaining > 0 ? 1 : 0
        }' "$2"
}

list="$(changed_files)" || stop "git diff against $base failed"
mapfile -t packages < <(printf '%s\n' "$list" | touched_packages | outermost)
if [ "${#packages[@]}" -eq 0 ]; then
    echo "debtcheck: no package touched against $base, nothing to judge"
    exit 0
fi

echo "debtcheck: ${#packages[@]} package(s) touched against $base: ${packages[*]}"

gate="${RIGOR_GATE_DIR:-/data/simple-cache/gate-debt}"
clang="${RIGOR_CLANG:-/data/simple-cache/gate-tc/llvm/bin/clang-19}"
sysroot="${RIGOR_SYSROOT:-/data/simple-cache/gate-tc/sysroot}"
mbedtls="${RIGOR_MBEDTLS:-/data/simple-cache/gate-tc/mbedtls}"
baseline="${DEBTCHECK_BASELINE:-$root/tools/debt/baseline.tsv}"
[ -f "$gate/tools/debt.sh" ] || stop "no gate directory with tools/debt.sh at $gate (RIGOR_GATE_DIR)"
[ -x "$gate/out/release/rigor" ] || stop "the gate at $gate has no built programs in out/release"
[ -x "$clang" ] || stop "no clang at $clang (RIGOR_CLANG)"
[ -d "$sysroot" ] || stop "no sysroot at $sysroot (RIGOR_SYSROOT)"
[ -f "$baseline" ] || stop "no baseline at $baseline"

cd "$root" || stop "cannot enter $root"
report="$(mktemp "${TMPDIR:-/tmp}/debtcheck.XXXXXX")" || stop "cannot make a temporary file"
changed="$(mktemp "${TMPDIR:-/tmp}/debtcheck-changed.XXXXXX")" || { rm -f -- "$report"; stop "cannot make a temporary file"; }
trap 'rm -f -- "$report" "$changed"' EXIT
printf '%s\n' "$list" > "$changed" || stop "cannot write the changed files"
RIGOR_GATE_DIR="$gate" RIGOR_CLANG="$clang" RIGOR_SYSROOT="$sysroot" RIGOR_MBEDTLS="$mbedtls" \
    bash "$gate/tools/debt.sh" --cell "${DEBTCHECK_CELL:-simple}" --baseline "$baseline" "${packages[@]}" > "$report"
status=$?
cat "$report"
if grep -qE '^(count	)?unit-not-scanned	' "$report"; then
    stop "a source did not scan (unit-not-scanned): the result is not valid"
fi
if [ "$status" -eq 1 ]; then
    credit "$baseline" "$report" "$changed" "$base"
    case $? in
        0) status=0 ;;
        1) status=1 ;;
        *) stop "the credit of old header debt failed" ;;
    esac
fi
if [ "$status" -eq 0 ]; then
    echo "debtcheck: no finding beyond the baseline"
elif [ "$status" -eq 1 ]; then
    echo "debtcheck: findings beyond tools/debt/baseline.tsv: fix them; the baseline only shrinks" >&2
fi
exit "$status"
