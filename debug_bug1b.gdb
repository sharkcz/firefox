set pagination off
set breakpoint pending on
break TypedArrayObject.cpp:1767
run -f js/src/tests/shell.js -f js/src/tests/non262/shell.js -f js/src/tests/non262/TypedArray/shell.js -f js/src/tests/non262/TypedArray/constructor-iterable-packed-array.js
# Examine vp contents
printf "=== vp analysis ===\n"
printf "vp = %p\n", vp
printf "vp[0] (callee) = 0x%lx\n", ((unsigned long*)vp)[0]
printf "vp[1] (this)   = 0x%lx\n", ((unsigned long*)vp)[1]
# The caller is JIT code. Examine the stack frames
printf "\n=== Stack around return ===\n"
# r8 = ICTailCallReg (now r27), r31=FP, r1=SP
printf "r1 (SP) = %p\n", $r1
printf "r31 (FP) = %p\n", $r31
printf "r26 (ICStubReg) = %p\n", $r26
printf "r27 (ICTailCallReg) = %p\n", $r27
printf "LR = %p\n", $lr
# Dump stack from SP upward
printf "\n=== Stack dump (SP upward) ===\n"
x/32gx $r1
# Examine the caller's code at the return address (frame #1)
printf "\n=== Caller (JIT code) around return addr ===\n"
# frame #1 return address
set $ret_addr = *(unsigned long*)($r1 + 0)
printf "Return address (from stack) = 0x%lx\n", $ret_addr
printf "LR = 0x%lx\n", $lr
# Disassemble around the callsite
printf "\n=== Disasm around LR-64..LR+16 ===\n"
x/24i $lr - 64
# Check CallNativeGetter's vp argument from C ABI
# vp was in r5 at function entry; let's see what the wrapper set up
printf "\n=== vp memory dump ===\n"
x/12gx vp - 4
quit
