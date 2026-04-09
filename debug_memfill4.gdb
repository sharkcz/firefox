set pagination off
set debuginfod enabled off
break Instance::memFill_m32 if byteOffset >= 65000
run --ion-eager --wasm-compiler=baseline -e "const libdir='js/src/jit-test/lib/'; load(libdir+'prologue.js'); load(libdir+'wasm.js');" -f js/src/jit-test/tests/wasm/spec/spec/harness/harness.js -f js/src/jit-test/tests/wasm/spec/spec/memory_fill.wast.js
printf "\n=== In memFill_m32, about to return ===\n"
# Set a hardware break on the return instruction
# Find the return address (LR)
printf "LR = %p\n", $lr
# Break right at the return address
break *$lr
continue
printf "\n=== At return address (thunk after call) ===\n"
printf "r3 = %ld (0x%lx)\n", $r3, $r3
printf "PC = %p\n", $pc
x/4i $pc
quit
