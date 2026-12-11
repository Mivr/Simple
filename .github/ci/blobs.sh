#!/usr/bin/env bash
# .github/ci/blobs.sh: the archives of the toolchain trees (each fetched_tree of gate/toolchains/BUCK: url, sha256, size_bytes) as blobs of
# the node's CAS, so that a build job's node holds them before it starts and Buck2 neither downloads nor uploads them.
#   blobs.sh key        the key for GitHub's cache: the sha256 of the archives' digests
#   blobs.sh fetch DIR  download each archive into DIR as SHA256-SIZE, kept only if its content has that digest
#   blobs.sh load DIR   move each archive of DIR whose content has the digest of its name into the node's CAS ($BUCK2_AUTO_STATE/store/cas),
#                       before the node starts; then delete DIR, with anything in it that is not such an archive
# Run from Simple's root after setup.sh.
set -euo pipefail

# archives: SHA256 SIZE URL of each fetched_tree
archives() {
  awk '/^fetched_tree\(/ { inside = 1; url = sha = size = "" }
       inside && $1 == "url" { url = $3 }
       inside && $1 == "sha256" { sha = $3 }
       inside && $1 == "size_bytes" { size = $3 }
       inside && /^\)/ { print sha, size, url; inside = 0 }' gate/toolchains/BUCK | tr -d '",' \
    | grep -E '^[0-9a-f]{64} [0-9]+ https://[^ ]+$'
}

# matches FILE SHA256 SIZE: FILE's content has this digest
matches() {
  [ "$(stat -c %s "$1")" = "$3" ] && [ "$(sha256sum < "$1" | cut -c1-64)" = "$2" ]
}

key() {
  archives | cut -d' ' -f1,2 | sort | sha256sum | cut -c1-64
}

fetch() {
  local dir="$1" sha size url part
  mkdir -p "$dir"
  while read -r sha size url; do
    part="$dir/$sha-$size.part"
    curl -fsSL --retry 3 --max-time 1200 -o "$part" "$url"
    matches "$part" "$sha" "$size" || { echo "blobs: $url does not have the digest $sha-$size" >&2; exit 1; }
    mv "$part" "$dir/$sha-$size"
  done < <(archives)
  du -sh "$dir"
}

load() {
  local dir="$1" cas="$BUCK2_AUTO_STATE/store/cas/d2" sha size loaded=0 listed=0
  mkdir -p "$cas"
  while read -r sha size _; do
    listed=$((listed + 1))
    [ -f "$dir/$sha-$size" ] || continue
    if matches "$dir/$sha-$size" "$sha" "$size"; then
      mv "$dir/$sha-$size" "$cas/$sha-$size-0"
      loaded=$((loaded + 1))
    else
      echo "blobs: $sha-$size does not have the digest of its name; Buck2 uploads it" >&2
    fi
  done < <(archives)
  rm -rf "$dir"
  echo "blobs: $loaded of $listed toolchain archives in the node's CAS"
}

case "${1:-}" in
  key) key ;;
  fetch) fetch "${2:?blobs.sh fetch DIR}" ;;
  load) load "${2:?blobs.sh load DIR}" ;;
  *) echo "usage: blobs.sh key | fetch DIR | load DIR" >&2; exit 2 ;;
esac
