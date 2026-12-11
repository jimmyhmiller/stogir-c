#!/bin/zsh
set -euo pipefail
export DEVELOPER_DIR="${DEVELOPER_DIR:-/Library/Developer/CommandLineTools}"
COIL=${COIL:-coil}
PROJECT=$(cd "$(dirname $0)/.." && pwd)
mkdir -p "$PROJECT/out/bin"
MODE_FLAGS=()
if [[ "${1:-}" == "--release" ]]; then
  MODE_FLAGS=(--release --backend llvm)
fi
"$COIL" build "$PROJECT" --meta-opt=2 "${MODE_FLAGS[@]}" -o "$PROJECT/out/bin/stogir-cc"
echo "Built $PROJECT/out/bin/stogir-cc"
