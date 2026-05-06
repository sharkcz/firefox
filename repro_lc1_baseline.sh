#!/usr/bin/env bash
# Variant of repro_lc1.sh that disables wasm Ion (optimizing) compilation
# via per-profile user.js, leaving baseline as the only wasm tier. Used to
# confirm baseline runs clean across many iterations.
#
# Lifetime: transient. Delete with the rest of the [lc1-*] code when the
# Ion miscompile is fixed.
#
# Usage:
#   ./repro_lc1_baseline.sh [iterations=100] [timeout_sec=30] [out=/tmp/lc-multi-baseline.log]

set -u
ITERS="${1:-100}"
TIMEOUT="${2:-30}"
OUT="${3:-/tmp/lc-multi-baseline.log}"
URL="https://grantkot.com/lc1/"
FIREFOX="obj-ff-ppc64/dist/bin/firefox"

cd "$(dirname "$0")"

if [[ ! -x "$FIREFOX" ]]; then
  echo "ERROR: $FIREFOX not built" >&2
  exit 1
fi
if [[ -z "${DISPLAY:-}" ]]; then
  echo "ERROR: DISPLAY not set." >&2
  exit 1
fi

cleanup() {
  pkill -KILL -f "$FIREFOX" 2>/dev/null || true
}
trap cleanup EXIT INT TERM

: > "$OUT"
HITS=0
for i in $(seq 1 "$ITERS"); do
  PROF="/tmp/ff-lc-prof-$$"
  rm -rf "$PROF" && mkdir -p "$PROF"
  cat > "$PROF/user.js" <<'EOF'
user_pref("javascript.options.wasm_optimizingjit", false);
user_pref("javascript.options.wasm_baselinejit", true);
EOF
  RAW="/tmp/lc-iter-$$.log"

  MOZ_DISABLE_CONTENT_SANDBOX=1 \
    timeout --signal=KILL "$TIMEOUT" \
    "$FIREFOX" --no-remote --profile "$PROF" "$URL" > "$RAW" 2>&1 || true

  pkill -KILL -f "$FIREFOX" 2>/dev/null || true
  rm -rf "$PROF"

  if grep -q 'kind=4' "$RAW"; then
    HITS=$((HITS + 1))
    {
      echo "=== ITER $i ==="
      grep 'kind=4' "$RAW"
    } >> "$OUT"
    echo "[iter $i] HIT (total hits: $HITS)" >&2
  else
    echo "[iter $i] miss" >&2
  fi
  rm -f "$RAW"
done

echo "DONE: $HITS hits out of $ITERS iterations -> $OUT" >&2
