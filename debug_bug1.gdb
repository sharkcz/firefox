set pagination off
set print pretty on
set breakpoint pending on
# Break when the DBG-FAIL code path detects corruption
break TypedArrayObject.cpp:1767
run -f js/src/tests/shell.js -f js/src/tests/non262/shell.js -f js/src/tests/non262/TypedArray/shell.js -f js/src/tests/non262/TypedArray/constructor-iterable-packed-array.js
# When it stops, get backtrace and register state
bt 30
info registers r0 r1 r2 r3 r4 r5 r6 r7 r8 r9 r10 r11 r12 r14 r15 r26 r27 r31
# Look at vp area
x/16gx $r5
