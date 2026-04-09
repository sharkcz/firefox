set pagination off
set debuginfod enabled off
run --wasm-compiler=baseline -e "const libdir='js/src/jit-test/lib/'; load(libdir+'prologue.js'); load(libdir+'wasm.js');" -f js/src/jit-test/tests/wasm/compare-select-i32-i64.js
printf "\n=== CRASH at PC=%p ===\n", $pc
printf "LR=%p  SP=%p  FP=%p\n", $lr, $r1, $r31

# Walk the PPC64 back chain manually
printf "\n=== Manual stack walk ===\n"
set $frame = $r1
set $i = 0
while $i < 12
  set $back = *(unsigned long long*)$frame
  set $saved_lr = *(unsigned long long*)($frame + 16)
  printf "Frame %d: SP=%p  backchain=%p  savedLR=%p", $i, $frame, $back, $saved_lr
  # Try to resolve savedLR
  info symbol $saved_lr
  set $frame = $back
  set $i = $i + 1
  if $back == 0
    loop_break
  end
end

# Also dump more of the stack
printf "\n=== Stack dump from crash SP ===\n"
x/32gx $r1

# Check what's at LR
printf "\n=== Code at LR ===\n"
x/8i $lr - 16

quit
