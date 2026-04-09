set pagination off
set debuginfod enabled off
# Break on the C++ MemoryFill to get the wasm return address
break WasmInstance.cpp:760
run --wasm-compiler=baseline -e "const libdir='js/src/jit-test/lib/'; load(libdir+'prologue.js'); load(libdir+'wasm.js');" -f js/src/jit-test/tests/wasm/spec/spec/harness/harness.js -f js/src/jit-test/tests/wasm/spec/spec/memory_fill.wast.js
# Skip good calls, wait for the OOB one
# We know offset=65280 is the OOB call
# Set a conditional: only stop if byteOffset >= 65000
delete
break WasmInstance.cpp:760 if byteOffset >= 65000
continue
printf "\n=== OOB memFill call ===\n"
printf "byteOffset=%u value=%u len=%u memBase=%p\n", byteOffset, value, len, memBase
# Step through to see the return
finish
printf "\n=== After memFill (in WasmMemoryFill) ===\n"
printf "r3 = %d\n", $r3
# Continue to see if the trap check fires
finish
printf "\n=== After WasmMemoryFill (in thunk return?) ===\n"
printf "r3 = %d, PC=%p\n", $r3, $pc
# Step a few more times
stepi 10
printf "\n=== After 10 steps ===\n"
printf "r3 = %d, PC=%p\n", $r3, $pc
x/4i $pc
quit
