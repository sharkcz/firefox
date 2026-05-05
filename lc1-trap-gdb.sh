#!/usr/bin/env bash
# Helper to attach gdb to the running Firefox content process and source
# the lc.wasm Ion-miscompile capture script.
#
# Usage:
#   1. Start Firefox with content sandbox disabled so gdb can ptrace-attach:
#        MOZ_DISABLE_CONTENT_SANDBOX=1 ~/Work/firefox/obj-ff-ppc64/dist/bin/firefox \
#          --no-remote --profile /tmp/ff-lc-prof "https://grantkot.com/lc1/"
#   2. In another terminal, run this script. It picks the firefox child
#      content process (the one running lc.wasm in a worker), attaches,
#      sources lc1-trap-gdb.gdb, and lets it intercept the SIGBUS.
#   3. Wait until the page hangs; gdb prints VR/GPR/stack dump then drops
#      to interactive prompt for further poking.
#
# Lifetime: transient. Delete (this + lc1-trap-gdb.gdb) when the lc.wasm
# Ion miscompile is fixed.

set -u

PROCS=$(pgrep -f "firefox.*Content" 2>/dev/null || pgrep -f "firefox-bin" 2>/dev/null)
if [ -z "$PROCS" ]; then
  PROCS=$(pgrep -x firefox-bin 2>/dev/null || pgrep -x firefox 2>/dev/null)
fi

if [ -z "$PROCS" ]; then
  echo "No firefox process found." >&2
  exit 1
fi

if [ "$(echo "$PROCS" | wc -l)" -gt 1 ]; then
  echo "Multiple firefox PIDs found:"
  ps -fp $PROCS | head
  echo
  echo "Pick one with: gdb -p <pid> -x lc1-trap-gdb.gdb"
  echo "Hint: the content process running lc.wasm has the largest RSS and"
  echo "the most threads; check with: ps -o pid,nlwp,rss -p \$(pgrep firefox)"
  exit 1
fi

PID=$PROCS
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
GDB_SCRIPT="$SCRIPT_DIR/lc1-trap-gdb.gdb"

if [ ! -f "$GDB_SCRIPT" ]; then
  echo "Missing $GDB_SCRIPT" >&2
  exit 1
fi

echo "Attaching gdb to firefox PID $PID..."
exec gdb -p "$PID" -x "$GDB_SCRIPT"
