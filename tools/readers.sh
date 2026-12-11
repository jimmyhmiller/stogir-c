#!/bin/zsh
# Build and cache the precompiled stogir_c.readers artifact for fast incremental builds.
set -euo pipefail
COIL=${COIL:-coil}
PROJECT=$(cd "$(dirname $0)/.." && pwd)
cd "$PROJECT"
OUT="$PROJECT/out/readers"
mkdir -p "$OUT"
key=$( (cat "$(command -v "$COIL")"; "$COIL" --version;
        cat compiler/readers.coil compiler/dsls/cspec.coil;
        grep -v '^entry = ' Coil.toml) | shasum -a 256 | cut -c1-16 )
if [ -f "$OUT/current-$key" ] && [ -d "$OUT/$(cat "$OUT/current-$key")" ]; then
  echo "$OUT/$(cat "$OUT/current-$key")"
  exit 0
fi
log=$(mktemp "$OUT/build.XXXXXX")
trap 'rm -f "$log"' EXIT
if "$COIL" build-provider stogir_c.readers read-any -o "$OUT" --meta-opt=2 > "$log" 2>&1; then
  artifact=$(tail -1 "$log")
else
  cat "$log" >&2
  exit 1
fi
[ -d "$artifact" ] || { echo "readers.sh: artifact not built" >&2; cat "$log" >&2; exit 1; }
artifact=$(cd "$artifact" && pwd)
rm -f "$OUT"/current-*(N)
echo "${artifact:t}" > "$OUT/current-$key"
echo "$artifact"
