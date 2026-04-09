set pagination off
set debuginfod enabled off
handle SIGTRAP stop nopass
run -f js/src/tests/shell.js -f js/src/tests/non262/shell.js -f js/src/tests/non262/TypedArray/shell.js -f js/src/tests/non262/TypedArray/constructor-iterable-packed-array.js
# SIGTRAP from __builtin_trap()
printf "\n=== TRAPPED AT CORRUPTION ===\n"
bt 20
printf "\n=== Registers ===\n"
info registers
printf "\n=== Frame 0 (TypedArray_lengthGetter) ===\n"
info locals
printf "\n=== Frame 1 (CallNativeGetter) ===\n"
up
info args
info locals
printf "\n=== Frame 2 (VM wrapper / JIT) ===\n"
up
info frame
printf "\n=== Disassemble caller ===\n"
x/20i $pc - 40
printf "\n=== Frame 3 ===\n"
up
info frame
x/20i $pc - 40
printf "\n=== Frame 4 ===\n"
up
info frame
x/8i $pc - 16
printf "\n=== Full stack from innermost SP ===\n"
# Go back to innermost frame
frame 0
x/96gx $r1
quit
