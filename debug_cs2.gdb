set pagination off
set debuginfod enabled off
run --wasm-compiler=baseline -e "const libdir='js/src/jit-test/lib/'; load(libdir+'prologue.js'); load(libdir+'wasm.js');" -f js/src/jit-test/tests/wasm/compare-select-i32-i64.js
printf "\n=== CRASH ===\n"
printf "PC = %p\n", $pc
printf "LR = %p\n", $lr
printf "SP = %p, FP = %p\n", $r1, $r31
printf "\nStack:\n"
x/24gx $r1
printf "\nLR points to:\n"
info symbol $lr
x/4i $lr - 8
quit
