set pagination off
set debuginfod enabled off
run --ion-regalloc=simple js/src/jit-test/tests/sunspider/check-string-fasta.js
printf "\n=== CRASH ===\n"
printf "PC=%p LR=%p CTR=%p r12=%p\n", $pc, $lr, $ctr, $r12
printf "SP=%p FP=%p\n", $r1, $r31
info symbol $r12
printf "\nCode at PC:\n"
x/8i $pc
printf "\nCode at LR:\n"
x/8i $lr
printf "\nStack:\n"
x/16gx $r1
printf "\nAll regs:\n"
info registers
quit
