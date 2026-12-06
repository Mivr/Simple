#!/usr/bin/env bash
# The gate-debt ratchet of plan/wave5/gate-debt.md: the packages of lib/, apps/ and systems/ that hold a file changed between
# <base-rev> and the work tree (committed and uncommitted, untracked files too) are judged by the gate's tools/debt.sh against
# tools/debt/baseline.tsv. Exit 0: no finding beyond the baseline (or no package touched); 1: findings beyond it, printed;
# 2: usage error or the tool cannot run. Environment: RIGOR_GATE_DIR, RIGOR_CLANG, RIGOR_SYSROOT, RIGOR_MBEDTLS (defaults: the
# lead's paths), DEBTCHECK_BASELINE (default tools/debt/baseline.tsv of the work tree), DEBTCHECK_CELL (default simple), DEBTCHECK_BASE (the revision the touched set is taken against, default <base-rev>).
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
trap 'rm -f -- "$report"' EXIT
RIGOR_GATE_DIR="$gate" RIGOR_CLANG="$clang" RIGOR_SYSROOT="$sysroot" RIGOR_MBEDTLS="$mbedtls" \
    bash "$gate/tools/debt.sh" --cell "${DEBTCHECK_CELL:-simple}" --baseline "$baseline" "${packages[@]}" > "$report"
status=$?
cat "$report"
if grep -qE '^(count	)?unit-not-scanned	' "$report"; then
    stop "a source did not scan (unit-not-scanned): the result is not valid"
fi
if [ "$status" -eq 0 ]; then
    echo "debtcheck: no finding beyond the baseline"
elif [ "$status" -eq 1 ]; then
    echo "debtcheck: findings beyond tools/debt/baseline.tsv: fix them; the baseline only shrinks" >&2
fi
exit "$status"
