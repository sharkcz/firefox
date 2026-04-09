set pagination off
set debuginfod enabled off
handle SIGTRAP stop nopass

# Strategy: the __builtin_trap fires on corruption.
# When we hit it, use 'reverse debugging' isn't available, so instead
# let's disable ASLR and get a stable address.
set disable-randomization on

break TypedArrayObject.cpp:1767
run -f js/src/tests/shell.js -f js/src/tests/non262/shell.js -f js/src/tests/non262/TypedArray/shell.js -f js/src/tests/non262/TypedArray/constructor-iterable-packed-array.js

printf "\n=== FIRST HIT: get stable address ===\n"
frame 1
set $stable_ret = $pc
printf "JIT return = %p\n", $stable_ret

# Now restart with a breakpoint at the bctrl (4 bytes before return)
delete
break *($stable_ret - 4)
run

# The bctrl breakpoint might hit many times (good calls too).
# We need to check each time if vp is set up correctly.
# r5 will be vp after the argument shuffling.
# But at the bctrl, the arg shuffling has already happened:
# r3=cx, r4=argc, r5=vp, r11=native ptr (in CTR)

printf "\n=== AT BCTRL (call to native) ===\n"
printf "r3 (cx)   = %p\n", $r3
printf "r4 (argc) = %u\n", $r4
printf "r5 (vp)   = %p\n", $r5
printf "vp[0] = 0x%lx\n", *(unsigned long*)$r5
printf "vp[1] = 0x%lx\n", *(unsigned long*)($r5 + 8)

# Check if vp[1] is a valid TypedArray
set $vp1 = *(unsigned long*)($r5 + 8)
set $vp1_tag = $vp1 >> 47
set $vp1_ptr = $vp1 & 0x00007fffffffffff
printf "vp[1] tag = 0x%lx, ptr = %p\n", $vp1_tag, $vp1_ptr

# Is this the corrupt call? Check if vp[0] == vp[1] payload patterns
set $vp0 = *(unsigned long*)$r5
set $vp0_ptr = $vp0 & 0x00007fffffffffff
printf "vp[0] ptr = %p\n", $vp0_ptr

# Continue to see if the NEXT hit is the corrupt one
continue
printf "\n=== 2ND HIT ===\n"
printf "r5 (vp) = %p, vp[0]=0x%lx, vp[1]=0x%lx\n", $r5, *(unsigned long*)$r5, *(unsigned long*)($r5+8)

# Keep going until the trap fires
continue
printf "\n=== 3RD HIT ===\n"
printf "r5 (vp) = %p, vp[0]=0x%lx, vp[1]=0x%lx\n", $r5, *(unsigned long*)$r5, *(unsigned long*)($r5+8)

continue
printf "\n=== 4TH+ HIT ===\n"
printf "r5 (vp) = %p, vp[0]=0x%lx, vp[1]=0x%lx\n", $r5, *(unsigned long*)$r5, *(unsigned long*)($r5+8)

bt 5
quit
