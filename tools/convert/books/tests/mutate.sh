#!/bin/bash
cd /data/simple-wt/T651b || exit 1
export BUCK2_BIN=/home/mihail/orca-docker/dev-image/buck2 TMPDIR=/data/simple-cache/T651b/tmp
OUT=/data/simple-cache/T651b/mut
mkdir -p "$OUT"
SRC=tools/convert/books/src
buck() {
    mode=$1
    shift
    GIT_DIR=/nonexistent-for-buck2-identity gate/tools/buck2 build "$@" --target-platforms toolchains//:linux_$mode --console simple --show-full-output > "$OUT/$mode.out" 2> "$OUT/$mode.err"
}
mutant() {
    name=$1
    file=$2
    from=$3
    to=$4
    git checkout -q -- "$SRC"
    python3 -I - "$file" "$from" "$to" <<'PY'
import sys
path, old, new = sys.argv[1:4]
text = open(path).read()
if text.count(old) != 1:
    sys.exit("pattern not unique: " + old)
open(path, "w").write(text.replace(old, new))
PY
    [ $? -eq 0 ] || { echo "$name: PATTERN FAILED"; return; }
    buck release //tools/convert/books/...
    failed=$(python3 /data/simple-wt/count_results.py "$OUT/release.out" | head -3 | tr '\n' ' ')
    grep -h '"status":"fail"' $(awk '/_results /{print $2}' "$OUT/release.out") 2>/dev/null | sed 's/.*"id":"\([^"]*\)".*/\1/' | tr '\n' ' ' > "$OUT/$name.failed"
    buck fuzz //tools/convert/books:books_fuzz__bin
    bin=$(awk '$1 ~ /books_fuzz__bin$/ {print $2}' "$OUT/fuzz.out")
    (cd "$OUT" && rm -f crash-* && setarch -R "$bin" -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048 > "$name.fuzz" 2>&1)
    runs=$(grep -c . "$OUT/$name.fuzz")
    echo "$name: tests: $failed | directed failing: $(cat $OUT/$name.failed) | fuzz exit-crash: $(ls $OUT/crash-* 2>/dev/null | wc -l) | $(grep -m1 -o '#[0-9]*.pulse\|Test unit written' $OUT/$name.fuzz | tail -1)"
}
mutant pool_check $SRC/books_convert_emit.c 'rose == predicted ? pool_of(out->kind) : TEXT_REFUSED' 'rose != predicted ? pool_of(out->kind) : TEXT_REFUSED'
mutant pending_code $SRC/books_convert_invoices.c 'if (texts.pending != NULL) return books_convert_stop(frame, shape.kind, texts.pending, reading.invoice);' 'if (false) return books_convert_stop(frame, shape.kind, texts.pending, reading.invoice);'
mutant past_payload $SRC/books_convert.c 'if (!books_convert_zero(record->payload + row->old_bytes, CONVERT_OLD_PAYLOAD_BYTES - row->old_bytes)) {' 'if (false) {'
mutant month_request $SRC/books_convert.c '{0x1033, 11}' '{0x1033, 10}'
mutant whole_text $SRC/books_convert_text.c 'return stage->state.len == declared;' 'return true;'
mutant code_shape $SRC/books_convert_text.c 'books_convert_code_ok(row->field, stage->text, stage->state.len);' '(books_convert_code_ok(row->field, stage->text, stage->state.len) || true);'
mutant reading_person $SRC/books_convert_invoices.c 'if (old->person != 0) return books_convert_stop(frame, INVOICES_READING_SET' 'if (false && old->person != 0) return books_convert_stop(frame, INVOICES_READING_SET'
mutant closed_time $SRC/books_convert_plain.c 'CLOSED_TIME_AT = 8' 'CLOSED_TIME_AT = 4'
git checkout -q -- "$SRC"
git status --short "$SRC"
echo mutation finished
