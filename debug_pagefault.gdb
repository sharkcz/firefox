set pagination off
set debuginfod enabled off
break ArrayBufferObject.cpp:1697
run -e "const libdir='js/src/jit-test/lib/'; load(libdir+'prologue.js'); load(libdir+'wasm.js');" -f js/src/jit-test/lib/wasm-spec.js -f js/src/jit-test/tests/wasm/spec/spec/memory_fill.wast.js
printf "\n=== Hit assertion ===\n"
info locals
printf "header = %p\n", header
printf "header->byteLength_ = %zu\n", header->byteLength_
printf "gc::SystemPageSize() = %zu\n", (size_t)65536
printf "committedSize = %zu\n", header->byteLength_ + (size_t)65536
printf "committedSize %% 65536 = %zu\n", (header->byteLength_ + (size_t)65536) % (size_t)65536
quit
