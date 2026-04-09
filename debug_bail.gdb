set pagination off
set debuginfod enabled off

# Break on the Bailout C++ function
break Bailout
run --wasm-compiler=baseline -e "const libdir='js/src/jit-test/lib/'; load(libdir+'prologue.js'); load(libdir+'wasm.js');" -f js/src/jit-test/tests/wasm/compare-select-i32-i64.js

# We'll hit Bailout multiple times. Skip the first 10 (the last one crashes)
printf "Hit Bailout #1\n"
continue
printf "Hit Bailout #2\n"
continue
printf "Hit Bailout #3\n"
continue
printf "Hit Bailout #4\n"
continue
printf "Hit Bailout #5\n"
continue
printf "Hit Bailout #6\n"
continue
printf "Hit Bailout #7\n"
continue
printf "Hit Bailout #8\n"
continue
printf "Hit Bailout #9\n"
continue
printf "Hit Bailout #10\n"
continue
printf "Hit Bailout #11 - this is the last before crash\n"
# If we get here, set a watchpoint or step through the return
# Actually we might hit the SIGSEGV instead of another Bailout
printf "PC=%p\n", $pc
bt 5
info registers r1 r3 r31 lr
quit
