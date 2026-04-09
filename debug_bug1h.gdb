set pagination off
set debuginfod enabled off
handle SIGTRAP stop nopass
run -f js/src/tests/shell.js -f js/src/tests/non262/shell.js -f js/src/tests/non262/TypedArray/shell.js -f js/src/tests/non262/TypedArray/constructor-iterable-packed-array.js
frame 1
set $ret = $pc
# Dump 1024 bytes before the return - this should cover the whole IC stub
printf "\n=== JIT code (1024 bytes before return) ===\n"
x/256i $ret - 1024
quit
