set pagination off
set debuginfod enabled off
break Bailout
run --ion-regalloc=simple js/src/jit-test/tests/sunspider/check-string-fasta.js
printf "\n=== In Bailout() ===\n"
printf "sp arg (r3) = %p\n", $r3
# Let Bailout() run and finish
finish
printf "\n=== Bailout returned: %d ===\n", $r3
# Now we're back in the bailout thunk. Step through:
printf "PC=%p SP=%p FP=%p\n", $pc, $r1, $r31
x/10i $pc
# Step through thunk to the resume point
stepi 5
printf "\n=== After thunk steps ===\n"
printf "PC=%p SP=%p FP=%p\n", $pc, $r1, $r31
# Continue to crash
continue
printf "\n=== CRASH ===\n"
printf "PC=%p LR=%p CTR=%p r12=%p\n", $pc, $lr, $ctr, $r12
bt 5
quit
