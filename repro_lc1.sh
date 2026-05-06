#!/usr/bin/env bash
# Run lc.wasm under Firefox in a loop on the user's existing X/XWayland
# display, capturing every kind=4 (wasm OOB) trap with its instrumentation.
#
# Lifetime: transient. Delete with the rest of the [lc1-*] code when the
# Ion miscompile is fixed.
#
# Usage (run from a terminal in the desktop session OR set DISPLAY first):
#   ./repro_lc1.sh [iterations=100] [timeout_sec=30] [out=/tmp/lc-multi.log]
#
# If running over ssh, set DISPLAY/XAUTHORITY first, e.g.
#   DISPLAY=:0 XAUTHORITY=$(loginctl show-session $(loginctl | awk '/seat/{print $1}' | head -1) -p Display | cut -d= -f2) \
#     ./repro_lc1.sh
# Or just run it from a terminal already in the desktop session (those
# vars will be inherited).

set -u
ITERS="${1:-100}"
TIMEOUT="${2:-30}"
OUT="${3:-/tmp/lc-multi.log}"
STOP_ON_HIT="${4:-0}"  # 1 = break on first kind=4 hit
URL="https://grantkot.com/lc1/"
FIREFOX="obj-ff-ppc64/dist/bin/firefox"

cd "$(dirname "$0")"

if [[ ! -x "$FIREFOX" ]]; then
  echo "ERROR: $FIREFOX not built" >&2
  exit 1
fi
if [[ -z "${DISPLAY:-}" ]]; then
  echo "ERROR: DISPLAY not set. Run from a desktop-session terminal," >&2
  echo "       or export DISPLAY/XAUTHORITY before invoking." >&2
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
      grep 'kind=4' "$RAW" | while IFS= read -r tl; do
        pc=$(echo "$tl" | grep -oE 'pc=0x[0-9a-f]+' | head -1)
        echo "$tl"
        grep -E "\\[lc1-tid\\] sig=11 ${pc} " "$RAW" | head -1 || true
        grep -E "\\[lc1-gpr\\] sig=11 ${pc} " "$RAW" | head -1 || true
        grep -E "\\[lc1-vr\\] sig=11 ${pc} " "$RAW" || true
        grep -E "\\[lc1-fpr\\] sig=11 ${pc} " "$RAW" || true
      done
    } >> "$OUT"
    echo "[iter $i] HIT (total hits: $HITS)" >&2
    if [[ "$STOP_ON_HIT" = "1" ]]; then
      echo "[stop_on_hit=1] breaking after first hit" >&2
      rm -f "$RAW"
      break
    fi
  else
    echo "[iter $i] miss" >&2
  fi
  rm -f "$RAW"
done

echo "DONE: $HITS hits out of $ITERS iterations -> $OUT" >&2
