#!/usr/bin/env bash
set -euo pipefail

if [ "$#" -ne 3 ]; then
    echo "usage: lake.sh <lakeprint binary> <raw file> <lake directory>" >&2
    exit 1
fi

lakeprint=$1
raw=$2
lake=$3
batch=$lake/.batch
sql=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/lake.sql
uv_bin=${LAKE_UV:-uv}
duckdb_pin=duckdb==2.0.1
export UV_CACHE_DIR=${UV_CACHE_DIR:-/data/simple-cache/lake/uv}

read -r -d '' driver <<'PYTHON' || true
import os
import sys

import duckdb


def literal(text):
    return "'" + str(text).replace("'", "''") + "'"


def synced(path):
    descriptor = os.open(path, os.O_RDONLY)
    try:
        os.fsync(descriptor)
    finally:
        os.close(descriptor)


def write_parts(connection, out_dir):
    parts = connection.execute("SELECT system, kind, day, first_seq, last_seq FROM lake_parts").fetchall()
    for system, kind, day, first_seq, last_seq in parts:
        folder = os.path.join(out_dir, str(system), str(kind), day)
        os.makedirs(folder, exist_ok=True)
        path = os.path.join(folder, "part-%d-%d.parquet" % (first_seq, last_seq))
        connection.execute("SET VARIABLE part_system = %d" % system)
        connection.execute("SET VARIABLE part_kind = %d" % kind)
        connection.execute("SET VARIABLE part_day = " + literal(day))
        connection.execute("COPY (FROM lake_part()) TO " + literal(path) + " (FORMAT parquet)")
        synced(path)
        synced(folder)


sql_path, rows_path, out_dir = sys.argv[1:4]
connection = duckdb.connect()
connection.execute("SET VARIABLE rows_path = " + literal(rows_path))
with open(sql_path, encoding="utf-8") as sql_file:
    connection.execute(sql_file.read())
write_parts(connection, out_dir)
PYTHON

finish() {
    if [ -d "$batch/out" ]; then
        (cd "$batch/out" && find . -type f -name '*.parquet' | sort) | while IFS= read -r part; do
            mkdir -p "$lake/$(dirname "$part")"
            mv -f "$batch/out/$part" "$lake/$part"
        done
    fi
    if [ -f "$batch/marks" ]; then
        mv -f "$batch/marks" "$lake/marks"
    fi
    sync
    rm -rf "$batch"
}

recover() {
    if [ -f "$batch/ready" ]; then
        finish
    elif [ -e "$batch" ]; then
        rm -rf "$batch"
    fi
}

start_lake() {
    if [ -f "$lake/marks" ]; then
        return
    fi
    if [ -d "$lake" ] && [ -n "$(ls -A "$lake")" ]; then
        echo "lake.sh: $lake has no marks file but is not empty" >&2
        exit 2
    fi
    mkdir -p "$lake"
    : > "$lake/marks"
}

print_batch() {
    local status=0
    mkdir -p "$batch/out"
    "$lakeprint" "$raw" "$lake/marks" > "$batch/printed" || status=$?
    if [ "$status" -ne 0 ]; then
        rm -rf "$batch"
        echo "lake.sh: lakeprint stopped with exit code $status" >&2
        exit 3
    fi
    grep '^[0-9]' "$batch/printed" > "$batch/rows.tsv" || [ "$?" -eq 1 ]
    grep -v '^[0-9]' "$batch/printed" > "$batch/marks" || [ "$?" -eq 1 ]
}

write_batch() {
    if [ -s "$batch/rows.tsv" ]; then
        "$uv_bin" run --offline --no-project --with "$duckdb_pin" python -I -c "$driver" "$sql" "$batch/rows.tsv" "$batch/out"
    fi
    sync
    : > "$batch/ready"
    sync
}

start_lake
recover
print_batch
write_batch
finish
