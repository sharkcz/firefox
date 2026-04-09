set pagination off
set debuginfod enabled off
run --wasm-compiler=baseline -e "const libdir='js/src/jit-test/lib/'; load(libdir+'prologue.js'); load(libdir+'wasm.js');" -f js/src/jit-test/tests/wasm/compare-select-i32-i64.js
printf "\n=== CRASH ===\n"
printf "PC=%p LR=%p CTR=%p r12=%p\n", $pc, $lr, $ctr, $r12

# The crash CTR value - check what's at that address (if readable)
printf "\nTrying to read memory at crash CTR:\n"
x/4x $ctr

# Check if the crash CTR looks like swept JIT code (0x5a pattern)
# JS_SWEPT_CODE_PATTERN = 0x5a
printf "\nChecking for swept code pattern (0x5a5a5a5a)...\n"

# The LR points to code after a previous successful bctrl.
# Let's find the ACTUAL code that did the bad mtctr+bctr by examining
# what the code does after the LR return point.
# Walk forward from LR to find the next mtctr/bctr sequence.
printf "\n=== Code after LR (looking for next mtctr) ===\n"
x/80i $lr

# Check r9, r11 which often hold function pointers
printf "\nr9=%p r11=%p\n", $r9, $r11

# Check if any registers hold swept-code-like patterns
printf "\nAll relevant regs:\n"
info registers r3 r4 r5 r6 r7 r8 r9 r10 r11 r12 r14 r15 r26 r27

quit
