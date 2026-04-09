set pagination off
set debuginfod enabled off

# Find where the crash lands relative to known code
run --wasm-compiler=baseline -e "const libdir='js/src/jit-test/lib/'; load(libdir+'prologue.js'); load(libdir+'wasm.js');" -f js/src/jit-test/tests/wasm/compare-select-i32-i64.js

printf "\n=== CRASH ===\n"
printf "PC=%p LR=%p CTR=%p\n", $pc, $lr, $ctr

# Check if LR is in a JitCode object
printf "\nLR code region check:\n"
# Get the JitCode* for the LR address by searching the JitCode list
# Actually, let's just check if LR is near any known symbols
info symbol $lr

# The key: what FUNCTION is being called through r12?
# Before the crash, a load64 sequence loaded r12 with a function address.
# Let's find that load64 by looking at the code before LR.
printf "\nCode before LR (the caller):\n"
x/20i $lr - 80

# Also check: is the crash in code that was recently compiled/patched?
# The code at LR should be a stable trampoline or baseline code.
# If it's been overwritten by sweeping (0x5a5a5a5a pattern), that's our answer.
printf "\nCode at LR:\n"
x/8i $lr

# Check for JS_SWEPT_CODE_PATTERN (0x5a) in the crash vicinity
printf "\nMemory around crash PC (checking for swept pattern):\n"
printf "r12 = %p\n", $r12
# The garbage r12 might be partially-swept code
printf "r12 bytes: %02x %02x %02x %02x %02x %02x %02x %02x\n", \
  ((unsigned char*)&$r12)[0], ((unsigned char*)&$r12)[1], \
  ((unsigned char*)&$r12)[2], ((unsigned char*)&$r12)[3], \
  ((unsigned char*)&$r12)[4], ((unsigned char*)&$r12)[5], \
  ((unsigned char*)&$r12)[6], ((unsigned char*)&$r12)[7]

quit
