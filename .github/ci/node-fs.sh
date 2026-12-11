#!/usr/bin/env bash
# .github/ci/node-fs.sh: mount an ext4 file system with no journal and no write barriers at $BUCK2_AUTO_STATE, backed by a sparse file on the
# runner's disk. NativeLink fsyncs every blob it writes; there an fsync reaches only the page cache of the backing file, so thousands of
# small uploads no longer stall. The node's state is scratch: a crash loses nothing that matters.
set -euo pipefail
image="$RUNNER_TEMP/node-fs.img"
truncate -s 40G "$image"
mkfs.ext4 -q -F -O ^has_journal -E lazy_itable_init=1,lazy_journal_init=1 "$image"
mkdir -p "$BUCK2_AUTO_STATE"
sudo mount -o loop,barrier=0,noatime "$image" "$BUCK2_AUTO_STATE"
sudo chown "$(id -u):$(id -g)" "$BUCK2_AUTO_STATE"
findmnt -no SOURCE,FSTYPE,OPTIONS "$BUCK2_AUTO_STATE"
