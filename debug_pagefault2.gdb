set pagination off
set debuginfod enabled off
# MOZ_ASSERT calls MOZ_ReportAssertionFailure which calls abort
catch signal SIGABRT
run -e "const libdir='js/src/jit-test/lib/'; load(libdir+'prologue.js'); load(libdir+'wasm.js');" -f js/src/jit-test/lib/wasm-spec.js -f js/src/jit-test/tests/wasm/spec/spec/memory_fill.wast.js
printf "\n=== Caught SIGABRT from assertion ===\n"
bt 10
# Go to the WasmArrayRawBuffer::Release frame
frame 3
info locals
info args
quit
