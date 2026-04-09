set pagination off
set debuginfod enabled off
run --wasm-compiler=baseline -e "const libdir='js/src/jit-test/lib/'; load(libdir+'prologue.js'); load(libdir+'wasm.js');" -f js/src/jit-test/tests/wasm/compare-select-i32-i64.js
printf "\n=== CRASH at PC=%p LR=%p ===\n", $pc, $lr
printf "All regs:\n"
info registers r0 r1 r2 r3 r4 r5 r6 r7 r8 r9 r10 r11 r12 r14 r15 r17 r18 r26 r27 r31 lr ctr

# Disassemble 128 bytes around LR
printf "\n=== JIT code around LR (256 bytes) ===\n"
x/64i $lr - 128

printf "\n=== JIT code after LR ===\n"
x/32i $lr

# The r12 value loaded for mtctr - what was it loading?
# Let me check the load64 sequence before LR-4:
printf "\n=== Load64 for mtctr ===\n"
x/8i $lr - 32
quit
