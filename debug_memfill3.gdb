set pagination off
set debuginfod enabled off
break Instance::memFill_m32 if byteOffset >= 65000
run --ion-eager --wasm-compiler=baseline -e "const libdir='js/src/jit-test/lib/'; load(libdir+'prologue.js'); load(libdir+'wasm.js');" -f js/src/jit-test/tests/wasm/spec/spec/harness/harness.js -f js/src/jit-test/tests/wasm/spec/spec/memory_fill.wast.js
finish
printf "\n=== After memFill_m32, in thunk, r3=%d ===\n", $r3
# Step through thunk return, watching r3
printf "Stepping through thunk...\n"
x/16i $pc
# Step 20 instructions, printing r3 each time
set $n = 0
while $n < 30
  stepi
  set $n = $n + 1
  if $r3 != -1
    printf "*** r3 CHANGED at step %d! r3=%ld (0x%lx) PC=%p\n", $n, $r3, $r3, $pc
    x/4i $pc - 4
    loop_break
  end
end
if $r3 == -1
  printf "r3 still -1 after 30 steps. PC=%p\n", $pc
  x/4i $pc
end
quit
