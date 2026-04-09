set pagination off
set debuginfod enabled off
handle SIGTRAP stop nopass
run -f js/src/tests/shell.js -f js/src/tests/non262/shell.js -f js/src/tests/non262/TypedArray/shell.js -f js/src/tests/non262/TypedArray/constructor-iterable-packed-array.js
# SIGTRAP from __builtin_trap()
printf "\n=== CAUGHT CORRUPTION ===\n"
# Frame 1 is the JIT caller
frame 1
printf "JIT caller PC = %p\n", $pc
printf "JIT caller LR = %p\n", $lr

# Disassemble a big region BEFORE the return address (the call site)
printf "\n=== JIT code disassembly (256 bytes before caller PC) ===\n"
x/64i $pc - 256

printf "\n=== JIT code disassembly (around caller PC) ===\n"
x/16i $pc - 16

# Examine registers at this frame
printf "\n=== JIT frame registers ===\n"
info registers r0 r1 r3 r4 r5 r6 r7 r8 r14 r15 r26 r27 r31

# Examine the vp array from frame 0
frame 0
printf "\n=== vp array (frame 0) ===\n"
printf "vp = %p\n", vp
printf "vp[0] = 0x%lx\n", ((unsigned long*)vp)[0]
printf "vp[1] = 0x%lx\n", ((unsigned long*)vp)[1]

# The receiver Handle in the VM wrapper points to the stack
# Let's find where vp[1] was pushed from by examining the JIT stack
printf "\n=== Stack from frame 0 SP to vp ===\n"
set $sp0 = $r1
x/48gx $sp0

quit
