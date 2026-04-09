set pagination off
set debuginfod enabled off
run --wasm-compiler=baseline -e "const libdir='js/src/jit-test/lib/'; load(libdir+'prologue.js'); load(libdir+'wasm.js');" -f js/src/jit-test/tests/wasm/compare-select-i32-i64.js
# Get 512 bytes of code after LR to find the next mtctr
printf "\n=== JIT code after LR (512 bytes) ===\n"
x/128i $lr
quit
