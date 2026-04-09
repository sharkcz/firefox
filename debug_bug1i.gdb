set pagination off
set debuginfod enabled off
handle SIGTRAP stop nopass

# Break at corruption detection
break TypedArrayObject.cpp:1767
run -f js/src/tests/shell.js -f js/src/tests/non262/shell.js -f js/src/tests/non262/TypedArray/shell.js -f js/src/tests/non262/TypedArray/constructor-iterable-packed-array.js

# We hit the corruption. Now find who wrote the bad value.
# vp[1] = this (wrong). vp[1] is at vp+8.
set $vp1_addr = (unsigned long*)(vp + 1)
set $bad_value = *$vp1_addr
printf "vp[1] address = %p\n", $vp1_addr
printf "vp[1] value = 0x%lx (wrong this)\n", $bad_value

# Now restart with a watchpoint. But we need to know the address first.
# The stack address changes between runs. Let's use a different approach:
# Break at the callsite BEFORE the native call and set a watchpoint there.

# Get the return address (JIT caller)
frame 1
set $jit_ret = $pc
printf "JIT return address = %p\n", $jit_ret
# The bctrl that called us is 4 bytes before the return
printf "bctrl at %p\n", $jit_ret - 4
# And the vp argument was passed in r5 (PPC64 ABI: r3=cx, r4=argc, r5=vp)
# When we return to frame 0, r5 was already used. But at the callsite,
# r5 = vp.

# Let's restart and break at the bctrl, then examine the state
delete
# Set breakpoint at the call instruction
break *($jit_ret - 4)
run
# Now we're at the bctrl BEFORE the native is called
printf "\n=== AT CALLSITE (before native call) ===\n"
printf "r3 (cx) = %p\n", $r3
printf "r4 (argc) = %d\n", $r4
printf "r5 (vp) = %p\n", $r5
printf "r11 (native ptr) = %p\n", $r11
printf "vp[0] = 0x%lx\n", *(unsigned long*)$r5
printf "vp[1] = 0x%lx\n", *(unsigned long*)($r5 + 8)
# Check tag of vp[1]
set $vp1_tag = (*(unsigned long*)($r5 + 8)) >> 47
printf "vp[1] tag = 0x%lx\n", $vp1_tag
# Check if this is the LAST call (corrupt one) or an earlier one
# The native should be TypedArray_lengthGetter
printf "r9 (native loaded) = %p\n", $r9
info symbol $r11
printf "\n=== Stack at callsite ===\n"
x/16gx $r1
quit
