set pagination off
set debuginfod enabled off

# Skip first 10 bailouts, then step carefully after the 10th
break Bailout
run --wasm-compiler=baseline -e "const libdir='js/src/jit-test/lib/'; load(libdir+'prologue.js'); load(libdir+'wasm.js');" -f js/src/jit-test/tests/wasm/compare-select-i32-i64.js

# Skip 9 bailouts
continue
continue
continue
continue
continue
continue
continue
continue
continue

# Now at Bailout #10 - the last successful one
printf "\n=== Bailout #10 entry ===\n"
printf "r3 (BailoutStack*) = %p\n", $r3
printf "r4 (bailoutInfo**) = %p\n", $r4

# Set a breakpoint on return from Bailout (finish)
finish

printf "\n=== Bailout #10 returned ===\n"
printf "ReturnReg (r3) = %d\n", $r3
printf "SP = %p, FP = %p, LR = %p\n", $r1, $r31, $lr

# Now we're back in the bailout thunk. Step through to see what happens
# The thunk does: pop(r5), moveToStackPtr(FP), jump(bailoutTail)
printf "\n=== Stepping through bailout thunk ===\n"
x/8i $pc
# Step a few instructions
stepi
stepi
stepi
printf "\n=== After restoring SP from FP ===\n"
printf "SP = %p, FP = %p\n", $r1, $r31
x/4i $pc

# Continue to let bailoutTail run, then the Ion code re-enters
# Delete the Bailout breakpoint and let it run to the crash
delete
continue

printf "\n=== CRASH ===\n"
printf "PC = %p, LR = %p\n", $pc, $lr
printf "SP = %p, FP = %p\n", $r1, $r31
printf "CTR = %p, r12 = %p\n", $ctr, $r12
bt 3
x/8i $lr - 16
quit
