set pagination off
set debuginfod enabled off
handle SIGTRAP stop nopass
run -f js/src/tests/shell.js -f js/src/tests/non262/shell.js -f js/src/tests/non262/TypedArray/shell.js -f js/src/tests/non262/TypedArray/constructor-iterable-packed-array.js
# Trapped in TypedArray_lengthGetter corruption
frame 1
set $jit_pc = $pc
set $jit_fp = $r31
printf "\n=== JIT caller state ===\n"
printf "PC (return addr) = %p\n", $jit_pc
printf "FP (r31) = %p\n", $jit_fp
printf "SP (r1) = %p\n", $r1

# The vp array
frame 0
printf "\nvp = %p\n", vp
printf "vp[0] (callee) = 0x%lx\n", ((unsigned long*)vp)[0]
printf "vp[1] (this)   = 0x%lx\n", ((unsigned long*)vp)[1]
set $callee_ptr = ((unsigned long*)vp)[0] & 0x00007fffffffffff
set $this_ptr = ((unsigned long*)vp)[1] & 0x00007fffffffffff
printf "callee payload = %p\n", $callee_ptr
printf "this payload   = %p\n", $this_ptr

# Dump a LARGE region of JIT code (512 bytes before the return)
frame 1
printf "\n=== JIT code (512 bytes before return) ===\n"
x/128i $jit_pc - 512

# Dump the region AFTER return too (continuation)
printf "\n=== JIT code (after return) ===\n"
x/32i $jit_pc

# Check memory at FP to understand the frame
printf "\n=== Memory at JIT FP ===\n"
x/16gx $jit_fp

# Check what was at vp[1] location - who wrote there
printf "\n=== Memory around vp ===\n"
x/8gx vp - 16

quit
