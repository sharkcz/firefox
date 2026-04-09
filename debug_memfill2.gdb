set pagination off
set debuginfod enabled off
# The wasm call to memFill goes through a builtin thunk.
# After the thunk returns, the wasm code checks ReturnReg (r3).
# Let's break on memFill_m32 and trace the return.
break Instance::memFill_m32
run --ion-eager --wasm-compiler=baseline -e "const libdir='js/src/jit-test/lib/'; load(libdir+'prologue.js'); load(libdir+'wasm.js');" -f js/src/jit-test/tests/wasm/spec/spec/harness/harness.js -f js/src/jit-test/tests/wasm/spec/spec/memory_fill.wast.js
# We'll hit memFill_m32 many times. Skip until the OOB one.
# The OOB call has byteOffset >= 65000
delete
break Instance::memFill_m32 if byteOffset >= 65000
continue
printf "\n=== OOB memFill_m32 ===\n"
printf "byteOffset=%u value=%u len=%u memBase=%p\n", byteOffset, value, len, memBase
# Watch r3 through the return
finish
printf "\n=== memFill_m32 returned, now in thunk ===\n"
printf "r3=%d (0x%lx)\n", $r3, $r3
# The thunk will return to wasm code. Let's step through
# Use 'finish' to return from the thunk
finish
printf "\n=== Thunk returned to wasm code ===\n"
printf "r3=%d (0x%lx) PC=%p\n", $r3, $r3, $pc
x/8i $pc
quit
