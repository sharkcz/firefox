set pagination off
set debuginfod enabled off
# Break when the OOB is detected - ReportTrapError is called
break ReportTrapError
run --ion-eager --wasm-compiler=baseline -e "const libdir='js/src/jit-test/lib/'; load(libdir+'prologue.js'); load(libdir+'wasm.js');" -f js/src/jit-test/tests/wasm/spec/spec/harness/harness.js -f js/src/jit-test/tests/wasm/spec/spec/memory_fill.wast.js
printf "\n=== ReportTrapError hit! ===\n"
bt 5
printf "r3=%ld\n", $r3
# Now get the return path
# finish out of ReportTrapError
finish
printf "After ReportTrapError: r3=%ld\n", $r3
# finish out of WasmMemoryFill
finish
printf "After WasmMemoryFill: r3=%ld\n", $r3
# finish out of MemoryFill
finish
printf "After MemoryFill: r3=%ld\n", $r3
# finish out of memFill_m32
finish
printf "After memFill_m32: r3=%ld PC=%p\n", $r3, $pc
# Set breakpoint at the next instruction (thunk return)
break *$pc
delete 1
continue
printf "\n=== In thunk after memFill returned ===\n"
printf "r3=%ld PC=%p\n", $r3, $pc
x/8i $pc
quit
