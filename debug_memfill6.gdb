set pagination off
set debuginfod enabled off
break Instance::memFill_m32
run --ion-eager --wasm-compiler=baseline -e "const libdir='js/src/jit-test/lib/'; load(libdir+'prologue.js'); load(libdir+'wasm.js');" -f js/src/jit-test/tests/wasm/spec/spec/harness/harness.js -f js/src/jit-test/tests/wasm/spec/spec/memory_fill.wast.js
# Skip 10 calls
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
# Now at a later call - get the LR before stepping out
printf "\n=== memFill_m32 entry ===\n"
printf "LR=%p r3=%ld\n", $lr, $r3
# Break at the return address
break *$lr
continue
printf "\n=== At return to caller (should be thunk code) ===\n"
printf "r3=%ld (0x%lx) PC=%p\n", $r3, $r3, $pc
x/4i $pc
# Now step through the thunk until we return to wasm code
# Look for blr instruction
stepi 20
printf "\n=== After 20 steps ===\n"
printf "r3=%ld (0x%lx) PC=%p\n", $r3, $r3, $pc
x/4i $pc
quit
