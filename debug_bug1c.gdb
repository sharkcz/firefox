set pagination off
set breakpoint pending on
set debuginfod enabled off

# Break right at the corruption detection in TypedArray_lengthGetter
# This only fires when thisIsTA is false
break TypedArrayObject.cpp:1767

run -f js/src/tests/shell.js -f js/src/tests/non262/shell.js -f js/src/tests/non262/TypedArray/shell.js -f js/src/tests/non262/TypedArray/constructor-iterable-packed-array.js

printf "\n=== CORRUPTION DETECTED ===\n"
printf "vp = %p, argc = %u\n", vp, argc
printf "vp[0] (callee) = 0x%lx\n", ((unsigned long*)vp)[0]
printf "vp[1] (this)   = 0x%lx\n", ((unsigned long*)vp)[1]

# Go up to CallNativeGetter to see the Handle
up
printf "\n=== In CallNativeGetter ===\n"
printf "callee Handle = %p -> 0x%lx\n", &callee, *(unsigned long*)callee.ptr_
printf "receiver Handle = %p -> 0x%lx\n", &receiver, *(unsigned long*)receiver.ptr_

# Go up to the VM wrapper / JIT code
up
printf "\n=== Frame 2 (VM wrapper or JIT) ===\n"
info frame
x/4i $pc - 8

# Go up one more
up
printf "\n=== Frame 3 ===\n"
info frame
x/4i $pc - 8

# Dump a big block of stack
printf "\n=== Stack from original SP upward ===\n"
# Get the outermost useful SP
down
down
down
printf "TypedArray_lengthGetter SP = %p\n", $r1
x/80gx $r1

quit
