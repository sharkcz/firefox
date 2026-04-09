set pagination off
set debuginfod enabled off
# Break at the call site in the thunk - use the C++ function
break Instance::memFill_m32
run --ion-eager --wasm-compiler=baseline -e "const libdir='js/src/jit-test/lib/'; load(libdir+'prologue.js'); load(libdir+'wasm.js');" -f js/src/jit-test/tests/wasm/spec/spec/harness/harness.js -f js/src/jit-test/tests/wasm/spec/spec/memory_fill.wast.js
# First hit - skip if not OOB
# Just continue past the first several calls
continue
continue
continue
continue
continue
continue
continue
continue
continue
continue
# This should be around the OOB call (call #11+)
printf "\n=== memFill_m32 hit ===\n"
printf "byteOffset=%u len=%u\n", byteOffset, len
# Step to return
finish
printf "After finish: r3=%ld (0x%lx)\n", $r3, $r3
# Set breakpoint at LR (the return address in the thunk)
break *$lr
continue
printf "\n=== At thunk return address ===\n"
printf "r3=%ld (0x%lx) PC=%p\n", $r3, $r3, $pc
x/8i $pc
quit
