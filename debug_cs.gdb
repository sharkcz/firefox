set pagination off
set debuginfod enabled off
run --wasm-compiler=baseline -e "const libdir='js/src/jit-test/lib/'; load(libdir+'prologue.js'); load(libdir+'wasm.js');" -f js/src/jit-test/tests/wasm/compare-select-i32-i64.js
bt 10
info registers r0 r1 r3 r4 r5 r31
x/4i $pc
quit
