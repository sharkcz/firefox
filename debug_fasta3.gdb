set pagination off
set debuginfod enabled off
# Break AFTER FinishBailoutToBaseline returns, just before the resume jump
# In generateBailoutTail, after pop(jitcodeReg) and before jump(jitcodeReg)
# Let's break on FinishBailoutToBaseline and see what it returns
break FinishBailoutToBaseline
run --ion-regalloc=simple js/src/jit-test/tests/sunspider/check-string-fasta.js
printf "\n=== FinishBailoutToBaseline entry ===\n"
printf "bailoutInfo = %p\n", $r3
finish
printf "\n=== FinishBailoutToBaseline returned: %d ===\n", $r3
printf "SP=%p FP=%p\n", $r1, $r31
# The code after this pops the resume address and jumps
# Let me step to find the resume address
x/8i $pc
stepi 3
printf "\nAfter 3 steps: PC=%p SP=%p\n", $pc, $r1
# The resume address should now be in a register or about to be popped
x/4i $pc
stepi
printf "\njitcodeReg popped: "
info registers r3 r4 r5 r6 r7 r8 r9 r10 r14
x/4i $pc
# Continue to crash
continue
printf "\n=== CRASH ===\n"
printf "PC=%p LR=%p r12=%p\n", $pc, $lr, $r12
x/4i $pc
x/8gx $r1
quit
