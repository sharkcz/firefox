# gdb script to capture register + stack state at the lc.wasm Ion-miscompile
# trap (wasm-function[210] at 0x1d0b6, lxvx f1, r24, r11).
#
# Source from: gdb -p $(pidof firefox) -x lc1-trap-gdb.gdb
# Or via the lc1-trap-gdb.sh helper at the top of the firefox tree.
#
# Lifetime: transient. Delete when the lc.wasm Ion miscompile is fixed.

set pagination off
set print thread-events off
set logging file /tmp/lc1-trap.log
set logging overwrite on
set logging on

# Don't pass SIGBUS/SIGSEGV through to the runtime — we want gdb to
# stop on the wasm OOB before SpiderMonkey's signal handler converts
# it to a JS RuntimeError.
handle SIGBUS  stop print nopass
handle SIGSEGV stop print nopass

# Mozilla's signal-thread chatter is noise. Silence it.
handle SIG32 SIG33 SIG34 SIG35 SIG36 nostop noprint nopass

# Hook that fires on every stop. When SIGBUS hits, dump everything.
define dump_trap_state
  printf "\n=== TRAP STATE ===\n"
  printf "thread: "
  thread
  printf "\n"

  printf "\n--- PC + surrounding code ---\n"
  x/i $pc
  disas $pc-128, $pc+16

  printf "\n--- key GPRs (wasm runtime) ---\n"
  # r1 = stack pointer (PPC64 ELFv2 SP)
  # r2 = TOC pointer
  # r24 = wasm linear memory base (Ion convention)
  # r11 = computed byte offset (= linear*16 + 304 for the trap site)
  # r4  = lane-0 of vr18 (extracted via mfvsrld; raw linear index)
  # r20 = i32.load 60(local_0) result (BASE = grid base address)
  # r21 = r4 + r20 = (linear*16) + BASE  (pre-add of 304)
  printf "  r1  (sp) = 0x%016lx\n", $r1
  printf "  r2  (toc)= 0x%016lx\n", $r2
  printf "  r4       = 0x%016lx  = linear * 16\n", $r4
  printf "  r11      = 0x%016lx  = computed memory offset (passed to lxvx)\n", $r11
  printf "  r20      = 0x%016lx  = grid BASE pointer (sim+60)\n", $r20
  printf "  r21      = 0x%016lx  = r20 + r4 (post-add)\n", $r21
  printf "  r24      = 0x%016lx  = wasm linear memory base\n", $r24

  printf "\n--- VRs holding the formula intermediates ---\n"
  printf "(per func[210] post-alloc LIR; if Ion compiled with the\n"
  printf " block-A allocation, the X coords are in vr1 and the constants\n"
  printf " 18/324 in vr2; for block B it's vr1=X, vr6=18, vr5=324.)\n"

  printf "\nvr1  (X coords or X*18 result):\n"
  print/x $vr1.uint128
  print    $vr1.v4_int32
  printf "\nvr2  (const 18/324 in block A; intermediate in block B):\n"
  print/x $vr2.uint128
  print    $vr2.v4_int32
  printf "\nvr3  (Z coords if block A allocation):\n"
  print/x $vr3.uint128
  print    $vr3.v4_int32
  printf "\nvr5  (const 324 if block B allocation):\n"
  print/x $vr5.uint128
  print    $vr5.v4_int32
  printf "\nvr6  (const 18 if block B allocation):\n"
  print/x $vr6.uint128
  print    $vr6.v4_int32
  printf "\nvr7  (Y coords if block A allocation):\n"
  print/x $vr7.uint128
  print    $vr7.v4_int32
  printf "\nvr8  (Y coords if block B allocation):\n"
  print/x $vr8.uint128
  print    $vr8.v4_int32

  printf "\nvr16 (intermediate v18 - linear-index v128 before reduce):\n"
  print/x $vr16.uint128
  print    $vr16.v4_int32
  printf "\nvr18 (final linear-index v128, lane 0 = r4):\n"
  print/x $vr18.uint128
  print    $vr18.v4_int32

  printf "\n--- spilled SIMD slots (sp+16 .. sp+416 in 16-byte stride) ---\n"
  printf "frame size unknown a priori; dump first 30 quadwords; STOP\n"
  printf "reading at the next non-SIMD-looking value.\n"
  x/30g $r1+16

  printf "\n--- backtrace (first 12 frames) ---\n"
  bt 12

  printf "\n=== END TRAP STATE ===\n"
  printf "log saved to /tmp/lc1-trap.log\n"
  printf "dropping to interactive prompt; type 'continue' to resume,\n"
  printf "or 'quit' to detach.\n"
end

# SpiderMonkey's wasm OOB trap handler. The signal-handler entry point
# converts SIGBUS into a WasmTrap_OutOfBounds; this static function is
# the C++ stub that fires from JIT'd code BEFORE unwinding to JS. Setting
# a breakpoint here means we see register state intact, including the
# faulting wasm code's GPRs/VRs.
#
# Symbol is file-static; libxul demangled name is `WasmHandleTrap()`.
# rbreak (regex) handles the case where multiple translation units export
# the same name. If the breakpoint doesn't fire, the faulting access is
# probably going through a different handler — fall through to the SIGBUS
# catch below.
rbreak WasmHandleTrap
commands
  silent
  printf "\n[lc1-gdb] hit WasmHandleTrap — dumping state\n"
  dump_trap_state
end

# Backstop: also catch SIGBUS directly so we don't miss the trap if the
# WasmHandleTrap symbol moved or got inlined.
catch signal SIGBUS
commands
  silent
  printf "\n[lc1-gdb] caught SIGBUS — dumping state\n"
  dump_trap_state
end

# Resume execution. Page is still loading or running; will trap shortly.
printf "\n[lc1-gdb] gdb attached, signal handlers armed.\n"
printf "[lc1-gdb] resuming firefox; will halt on first SIGBUS/SIGSEGV.\n"
printf "[lc1-gdb] (output also tee'd to /tmp/lc1-trap.log)\n\n"
continue
