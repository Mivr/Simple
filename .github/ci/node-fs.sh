#!/usr/bin/env bash
# .github/ci/node-fs.sh: mount an ext4 file system with no journal and no write barriers at $BUCK2_AUTO_STATE, backed by a sparse file on the
# runner's disk. NativeLink fsyncs every blob it writes; there an fsync reaches only the page cache of the backing file, so thousands of
# small uploads no longer stall. The node's state is scratch: a crash loses nothing that matters.
set -euo pipefail
image="$RUNNER_TEMP/node-fs.img"
truncate -s 40G "$image"
mkfs.ext4 -q -F -O ^has_journal -E lazy_itable_init=1,lazy_journal_init=1 "$image"
# Dirty pages may fill half of the memory before writers are throttled: the node's stores and buck-out share the runner's disk, and
# with the default limits a busy disk stalled the loop device, and with it every fsync of the node, for more than 30 s.
sudo sysctl -q -w vm.dirty_ratio=50 vm.dirty_background_ratio=30
echo "vm.dirty_ratio $(cat /proc/sys/vm/dirty_ratio), vm.dirty_background_ratio $(cat /proc/sys/vm/dirty_background_ratio)"
mkdir -p "$BUCK2_AUTO_STATE"
sudo mount -o loop,barrier=0,noatime "$image" "$BUCK2_AUTO_STATE"
sudo chown "$(id -u):$(id -g)" "$BUCK2_AUTO_STATE"
findmnt -no SOURCE,FSTYPE,OPTIONS "$BUCK2_AUTO_STATE"
